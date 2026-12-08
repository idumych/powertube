// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "MainWindow.h"

#include "DownloadWindow.h"
#include "ListItems.h"
#include "Messages.h"
#include "SettingsWindow.h"
#include "TemplatesWindow.h"
#include "TerminalWindow.h"

#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Node.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <Screen.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TabView.h>
#include <TextControl.h>

#include <algorithm>
#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"

static const bigtime_t kPollInterval = 250000;

enum {
	kTabResults = 0,
	kTabQueue,
	kTabHistory
};


// A list that asks for a context menu on the secondary button
class MediaListView : public BListView {
public:
	MediaListView(const char* name, BMenu* (*menuFor)(MediaListView*))
		:
		BListView(name, B_MULTIPLE_SELECTION_LIST),
		fMenuFor(menuFor)
	{
	}

	void MouseDown(BPoint where) override
	{
		uint32 buttons = 0;
		if (Window()->CurrentMessage() != NULL)
			Window()->CurrentMessage()->FindInt32("buttons", (int32*)&buttons);
		if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
			BListView::MouseDown(where);
			return;
		}
		int32 index = IndexOf(where);
		if (index < 0)
			return;
		if (!IsItemSelected(index))
			Select(index);
		BPopUpMenu* menu = static_cast<BPopUpMenu*>(fMenuFor(this));
		menu->SetTargetForItems(Window());
		menu->Go(ConvertToScreen(where), true, false, true);
	}

private:
	BMenu* (*fMenuFor)(MediaListView*);
};


static BMenu*
ResultMenu(MediaListView*)
{
	BPopUpMenu* menu = new BPopUpMenu("result", false, false);
	menu->SetAsyncAutoDestruct(true);
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download video" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadVideo)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download audio" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadAudio)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download with a command" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadCommand)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download video now"),
		new BMessage(kMsgQuickVideo)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download audio now"),
		new BMessage(kMsgQuickAudio)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem(B_TRANSLATE("Open in browser"), new BMessage(kMsgOpenPage)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Copy link"), new BMessage(kMsgCopyLink)));
	return menu;
}


static BMenu*
QueueMenu(MediaListView*)
{
	BPopUpMenu* menu = new BPopUpMenu("queue", false, false);
	menu->SetAsyncAutoDestruct(true);
	menu->AddItem(new BMenuItem(B_TRANSLATE("Cancel"), new BMessage(kMsgCancel)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Start now"), new BMessage(kMsgStartNow)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Retry"), new BMessage(kMsgRetry)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Remove"), new BMessage(kMsgRemove)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem(B_TRANSLATE("Show log"), new BMessage(kMsgShowLog)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Open in browser"), new BMessage(kMsgOpenPage)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Copy link"), new BMessage(kMsgCopyLink)));
	return menu;
}


static BMenu*
HistoryMenu(MediaListView*)
{
	BPopUpMenu* menu = new BPopUpMenu("history", false, false);
	menu->SetAsyncAutoDestruct(true);
	menu->AddItem(new BMenuItem(B_TRANSLATE("Open"), new BMessage(kMsgOpenFile)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Show in Tracker"),
		new BMessage(kMsgShowInTracker)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Download again"), new BMessage(kMsgRetry)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem(B_TRANSLATE("Show log"), new BMessage(kMsgShowLog)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Open in browser"), new BMessage(kMsgOpenPage)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Copy link"), new BMessage(kMsgCopyLink)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem(B_TRANSLATE("Move to Trash"), new BMessage(kMsgTrashFile)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Remove from history"),
		new BMessage(kMsgRemove)));
	return menu;
}


static BString
Trim(const char* text)
{
	BString s(text);
	s.Trim();
	return s;
}


// Tracker shows the folder with the file selected
static void
ShowInTracker(const std::string& path)
{
	BEntry entry(path.c_str());
	BEntry parent;
	entry_ref dirRef;
	if (entry.GetParent(&parent) != B_OK || parent.GetRef(&dirRef) != B_OK)
		return;
	BMessage message(B_REFS_RECEIVED);
	message.AddRef("refs", &dirRef);
	node_ref node;
	if (entry.GetNodeRef(&node) == B_OK)
		message.AddData("nodeRefToSelect", B_RAW_TYPE, &node, sizeof(node));
	BMessenger tracker("application/x-vnd.Be-TRAK");
	if (tracker.IsValid())
		tracker.SendMessage(&message);
	else
		be_roster->Launch(&dirRef);   // Linux: Hokku opens the folder with xdg-open
}


// Into the Trash as Tracker does it, so "Restore" knows where it came from
static bool
MoveToTrash(const std::string& path)
{
	BEntry entry(path.c_str());
	BPath trashPath;
	if (!entry.Exists() || find_directory(B_TRASH_DIRECTORY, &trashPath, true) != B_OK)
		return false;
	BDirectory trash(trashPath.Path());
	BString name = BPath(path.c_str()).Leaf();
	for (int i = 2; trash.Contains(name.String()); i++) {
		name = BPath(path.c_str()).Leaf();
		name << " " << i;
	}
#ifdef __HAIKU__
	{
		BNode node(&entry);
		BString original(path.c_str());
		node.WriteAttrString("_trk/original_path", &original);
	}
#else
	// Linux and V\OS: find_directory gives the freedesktop .../Trash/files, whose
	// sibling info/ holds where each file came from
	BPath info(trashPath);
	info.GetParent(&info);
	info.Append("info");
	create_directory(info.Path(), 0700);
	info.Append((BString(name) << ".trashinfo").String());
	BFile record(info.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	std::string text = TrashInfo(path, time(NULL));
	record.Write(text.data(), text.size());
#endif
	return entry.MoveTo(&trash, name.String()) == B_OK;
}


MainWindow::MainWindow()
	:
	BWindow(BRect(100, 100, 860, 660), B_TRANSLATE_SYSTEM_NAME(APP_TITLE), B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fPoll(NULL),
	fSettingsWindow(NULL),
	fTemplatesWindow(NULL),
	fTerminalWindow(NULL)
{
	LoadSettings(fSettings);
	_LoadTemplates();
	fThumbnails = std::make_unique<ThumbnailCache>();
	fDownloads = std::make_unique<DownloadManager>(fSettings);
	fDownloads->Load();
	fYtDlp.Start();

	fInput = new BTextControl("input", NULL, "", new BMessage(kMsgGo));
	fInput->TextView()->SetExplicitMinSize(BSize(be_plain_font->StringWidth("m") * 30,
		B_SIZE_UNSET));
	fGo = new BButton("go", B_TRANSLATE("Look up"), new BMessage(kMsgGo));

	fTabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	fTabs->AddTab(_BuildResultsTab());
	fTabs->TabAt(kTabResults)->SetLabel(B_TRANSLATE("Results"));
	fTabs->AddTab(_BuildQueueTab());
	fTabs->TabAt(kTabQueue)->SetLabel(B_TRANSLATE("Queue"));
	fTabs->AddTab(_BuildHistoryTab());
	fTabs->TabAt(kTabHistory)->SetLabel(B_TRANSLATE("History"));
	fTabs->SetBorder(B_NO_BORDER);
	fTabs->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(_BuildMenu())
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
				B_USE_SMALL_SPACING)
			.Add(new BStringView("label", B_TRANSLATE("Link or search:")))
			.Add(fInput)
			.Add(fGo)
		.End()
		.Add(fTabs);

	fInput->MakeFocus();
	SetDefaultButton(fGo);

	BRect frame = fSettings.frame;
	if (frame.IsValid() && BScreen(this).Frame().Contains(frame.LeftTop() + BPoint(40, 20))) {
		MoveTo(frame.LeftTop());
		ResizeTo(frame.Width(), frame.Height());
	} else
		CenterOnScreen();
	if (fSettings.tab >= 0 && fSettings.tab <= kTabHistory)
		fTabs->Select(fSettings.tab);

	_RefreshDownloads();
	_UpdateButtons();
	BMessage poll(kMsgPoll);
	fPoll = new BMessageRunner(BMessenger(this), &poll, kPollInterval);
	be_clipboard->StartWatching(BMessenger(this));
}


MainWindow::~MainWindow()
{
	be_clipboard->StopWatching(BMessenger(this));
	delete fPoll;
	if (fLookup)
		fLookup->Stop();
}


BMenuBar*
MainWindow::_BuildMenu()
{
	BMenuBar* bar = new BMenuBar("menu");
	BMenu* file = new BMenu(B_TRANSLATE("File"));
	file->AddItem(new BMenuItem(B_TRANSLATE("New search"), new BMessage(kMsgFocusInput), 'L'));
	file->AddItem(new BMenuItem(B_TRANSLATE("Look up link from clipboard"),
		new BMessage(kMsgPasteAndGo), 'V', B_SHIFT_KEY));
	file->AddSeparatorItem();
	file->AddItem(new BMenuItem(B_TRANSLATE("Terminal"), new BMessage(kMsgShowTerminal), 'T'));
	file->AddItem(new BMenuItem(B_TRANSLATE("Command templates"),
		new BMessage(kMsgShowTemplates)));
	file->AddSeparatorItem();
	BMenuItem* about = new BMenuItem(B_TRANSLATE("About PowerTube" B_UTF8_ELLIPSIS),
		new BMessage(B_ABOUT_REQUESTED));
	about->SetTarget(be_app);
	file->AddItem(about);
	file->AddItem(new BMenuItem(B_TRANSLATE("Settings" B_UTF8_ELLIPSIS),
		new BMessage(kMsgShowSettings), ','));
	file->AddSeparatorItem();
	file->AddItem(new BMenuItem(B_TRANSLATE("Quit"), new BMessage(B_QUIT_REQUESTED), 'Q'));
	bar->AddItem(file);

	BMenu* edit = new BMenu(B_TRANSLATE("Edit"));
	edit->AddItem(new BMenuItem(B_TRANSLATE("Cut"), new BMessage(B_CUT), 'X'));
	edit->AddItem(new BMenuItem(B_TRANSLATE("Copy"), new BMessage(B_COPY), 'C'));
	edit->AddItem(new BMenuItem(B_TRANSLATE("Paste"), new BMessage(B_PASTE), 'V'));
	edit->AddSeparatorItem();
	edit->AddItem(new BMenuItem(B_TRANSLATE("Select all"), new BMessage(kMsgSelectAll), 'A'));
	edit->SetTargetForItems(NULL);   // the focus view, or the window for Select all
	edit->ItemAt(edit->CountItems() - 1)->SetTarget(this);
	bar->AddItem(edit);

	BMenu* downloads = new BMenu(B_TRANSLATE("Downloads"));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Download video" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadVideo), 'D'));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Download audio" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadAudio), 'D', B_SHIFT_KEY));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Download with a command" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadCommand)));
	downloads->AddSeparatorItem();
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Cancel"), new BMessage(kMsgCancel)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Start now"), new BMessage(kMsgStartNow)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Retry"), new BMessage(kMsgRetry)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Remove"), new BMessage(kMsgRemove)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Show log"), new BMessage(kMsgShowLog)));
	downloads->AddSeparatorItem();
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Open"), new BMessage(kMsgOpenFile), 'O'));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Show in Tracker"),
		new BMessage(kMsgShowInTracker)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Open in browser"),
		new BMessage(kMsgOpenPage)));
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Copy link"), new BMessage(kMsgCopyLink)));
	downloads->AddSeparatorItem();
	downloads->AddItem(new BMenuItem(B_TRANSLATE("Clear history"),
		new BMessage(kMsgClearHistory)));
	bar->AddItem(downloads);

	BMenu* help = new BMenu(B_TRANSLATE("Help"));
	help->AddItem(new BMenuItem(B_TRANSLATE("PowerTube website"), new BMessage(kMsgWebsite)));
	bar->AddItem(help);
	return bar;
}


BView*
MainWindow::_BuildResultsTab()
{
	fResults = new MediaListView("results", ResultMenu);
	fResults->SetSelectionMessage(new BMessage(kMsgResultSelected));
	fResults->SetInvocationMessage(new BMessage(kMsgResultInvoked));
	fResultsLabel = new BStringView("resultsLabel",
		B_TRANSLATE("Type a link or what to search for, then Look up."));
	fResultsLabel->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fResultsLabel->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fAudioButton = new BButton("audio", B_TRANSLATE("Download audio" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadAudio));
	fVideoButton = new BButton("video", B_TRANSLATE("Download video" B_UTF8_ELLIPSIS),
		new BMessage(kMsgDownloadVideo));

	BView* tab = new BView(B_TRANSLATE("Results"), 0);
	BLayoutBuilder::Group<>(tab, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_SMALL_SPACING)
		.Add(new BScrollView("resultsScroll", fResults, 0, false, true))
		.AddGroup(B_HORIZONTAL)
			.Add(fResultsLabel, 1)
			.Add(new BButton("all", B_TRANSLATE("Select all"), new BMessage(kMsgSelectAll)))
			.Add(fAudioButton)
			.Add(fVideoButton)
		.End();
	return tab;
}


BView*
MainWindow::_BuildQueueTab()
{
	fQueue = new MediaListView("queue", QueueMenu);
	fQueue->SetSelectionMessage(new BMessage(kMsgQueueSelected));
	fQueue->SetInvocationMessage(new BMessage(kMsgShowLog));
	fCancelButton = new BButton("cancel", B_TRANSLATE("Cancel"), new BMessage(kMsgCancel));
	fStartNowButton = new BButton("startNow", B_TRANSLATE("Start now"),
		new BMessage(kMsgStartNow));
	fRetryButton = new BButton("retry", B_TRANSLATE("Retry"), new BMessage(kMsgRetry));
	fRemoveButton = new BButton("remove", B_TRANSLATE("Remove"), new BMessage(kMsgRemove));
	fLogButton = new BButton("log", B_TRANSLATE("Show log"), new BMessage(kMsgShowLog));

	BView* tab = new BView(B_TRANSLATE("Queue"), 0);
	BLayoutBuilder::Group<>(tab, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_SMALL_SPACING)
		.Add(new BScrollView("queueScroll", fQueue, 0, false, true))
		.AddGroup(B_HORIZONTAL)
			.Add(fLogButton)
			.AddGlue()
			.Add(fRemoveButton)
			.Add(fRetryButton)
			.Add(fStartNowButton)
			.Add(fCancelButton)
		.End();
	return tab;
}


BView*
MainWindow::_BuildHistoryTab()
{
	fHistory = new MediaListView("history", HistoryMenu);
	fHistory->SetSelectionMessage(new BMessage(kMsgHistorySelected));
	fHistory->SetInvocationMessage(new BMessage(kMsgOpenFile));
	fFilter = new BTextControl("filter", B_TRANSLATE("Filter:"), "",
		new BMessage(kMsgHistoryFilter));
	fFilter->SetModificationMessage(new BMessage(kMsgHistoryFilter));
	BPopUpMenu* types = new BPopUpMenu("types");
	const char* labels[] = {B_TRANSLATE("All"), B_TRANSLATE("Video"), B_TRANSLATE("Audio"),
		B_TRANSLATE("Command")};
	for (int i = 0; i < 4; i++) {
		BMessage* message = new BMessage(kMsgHistoryFilter);
		message->AddInt32("type", i - 1);
		types->AddItem(new BMenuItem(labels[i], message));
	}
	types->ItemAt(0)->SetMarked(true);
	fTypeFilter = new BMenuField("typeFilter", B_TRANSLATE("Type:"), types);
	fOpenButton = new BButton("open", B_TRANSLATE("Open"), new BMessage(kMsgOpenFile));
	fTrackerButton = new BButton("tracker", B_TRANSLATE("Show in Tracker"),
		new BMessage(kMsgShowInTracker));
	fAgainButton = new BButton("again", B_TRANSLATE("Download again"), new BMessage(kMsgRetry));
	fTrashButton = new BButton("trash", B_TRANSLATE("Move to Trash"),
		new BMessage(kMsgTrashFile));
	fHistoryRemoveButton = new BButton("historyRemove", B_TRANSLATE("Remove"),
		new BMessage(kMsgRemove));

	BView* tab = new BView(B_TRANSLATE("History"), 0);
	BLayoutBuilder::Group<>(tab, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fFilter, 2)
			.Add(fTypeFilter, 1)
		.End()
		.Add(new BScrollView("historyScroll", fHistory, 0, false, true))
		.AddGroup(B_HORIZONTAL)
			.Add(fOpenButton)
			.Add(fTrackerButton)
			.AddGlue()
			.Add(fTrashButton)
			.Add(fHistoryRemoveButton)
			.Add(fAgainButton)
		.End();
	return tab;
}


bool
MainWindow::QuitRequested()
{
	fSettings.frame = Frame();
	fSettings.tab = fTabs->Selection();
	SaveSettings(fSettings);
	// running downloads stop here and go on at the next start (yt-dlp keeps .part files)
	fDownloads.reset();
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
MainWindow::MenusBeginning()
{
	_UpdateButtons();
}


void
MainWindow::_Go(const BString& rawText)
{
	BString text = Trim(rawText);
	if (text.IsEmpty())
		return;
	_StopLookup();
	fInput->SetText(text);
	fLookupText = text;
	std::string target = SearchTarget(text.String(), fSettings.searchCount);
	fLookup = std::make_unique<Job>();
	fLookup->SetKeepOutput(true);
	fLookup->Start(InfoArgs(target, fSettings.Tool()));
	fGo->SetLabel(B_TRANSLATE("Stop"));
	fGo->SetMessage(new BMessage(kMsgStop));
	// the old results go, so nothing stale gets downloaded meanwhile
	while (BListItem* item = fResults->RemoveItem((int32)0))
		delete item;
	_UpdateButtons();
	BString label;
	label.SetToFormat(LooksLikeUrl(target) ? B_TRANSLATE("Looking up %s" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Searching for “%s”" B_UTF8_ELLIPSIS), text.String());
	fResultsLabel->SetText(label);
	fTabs->Select(kTabResults);
}


void
MainWindow::_StopLookup()
{
	if (fLookup) {
		fLookup->Stop();
		fLookup.reset();
	}
	fGo->SetLabel(B_TRANSLATE("Look up"));
	fGo->SetMessage(new BMessage(kMsgGo));
}


void
MainWindow::_LookupDone()
{
	int status = -1;
	fLookup->Done(&status);
	bool stopped = fLookup->Stopped();
	std::string output = fLookup->Output();
	fLookup.reset();
	fGo->SetLabel(B_TRANSLATE("Look up"));
	fGo->SetMessage(new BMessage(kMsgGo));
	if (stopped) {
		fResultsLabel->SetText(B_TRANSLATE("Stopped."));
		return;
	}

	std::vector<MediaInfo> entries;
	std::string listTitle, error;
	if (ParseLookupOutput(output, entries, listTitle, error)) {
		_ShowResults(entries, listTitle);
		return;
	}
	BString label;
	if (status == 127)
		label = B_TRANSLATE("yt-dlp couldn't be started. Is Python 3 installed?");
	else if (!error.empty())
		label = error.c_str();
	else
		label = B_TRANSLATE("Nothing found.");
	fResultsLabel->SetText(label);
	fResultsLabel->SetToolTip(label);
}


void
MainWindow::_ShowResults(const std::vector<MediaInfo>& entries, const std::string& listTitle)
{
	while (BListItem* item = fResults->RemoveItem((int32)0))
		delete item;
	fThumbnails->Forget();   // the old results' pictures; the lists reload theirs
	for (const MediaInfo& info : entries)
		fResults->AddItem(new ResultItem(info, fThumbnails.get()));
	// a search's "title" is just the words searched for
	fListTitle = LooksLikeUrl(fLookupText.String()) ? listTitle : "";
	BString label;
	if (entries.size() == 1)
		label = B_TRANSLATE("1 video");
	else if (!LooksLikeUrl(fLookupText.String()))
		label.SetToFormat(B_TRANSLATE("%d results"), (int)entries.size());
	else if (!listTitle.empty())
		label.SetToFormat(B_TRANSLATE("%d items in “%s”"), (int)entries.size(),
			listTitle.c_str());
	else
		label.SetToFormat(B_TRANSLATE("%d items"), (int)entries.size());
	if (entries.empty())
		label = B_TRANSLATE("Nothing found.");
	fResultsLabel->SetText(label);
	fResultsLabel->SetToolTip((const char*)NULL);
	if (entries.size() == 1)
		fResults->Select(0);
	fResults->MakeFocus();
	_UpdateButtons();
}


std::vector<MediaInfo>
MainWindow::_SelectedResults() const
{
	std::vector<MediaInfo> selected;
	int32 index;
	for (int32 i = 0; (index = fResults->CurrentSelection(i)) >= 0; i++)
		selected.push_back(static_cast<ResultItem*>(fResults->ItemAt(index))->Info());
	return selected;
}


void
MainWindow::_Download(DownloadType type, bool ask)
{
	std::vector<MediaInfo> entries = _SelectedResults();
	if (entries.empty())
		return;
	if (ask || type == kTypeCommand) {
		DownloadWindow* window = new DownloadWindow(BMessenger(this), entries, type,
			fSettings, fTemplates, fListTitle);
		window->Show();
		return;
	}
	BMessage add(kMsgAddDownloads);
	for (const MediaInfo& info : entries) {
		Download d;
		d.url = info.url;
		d.title = info.title;
		d.uploader = info.uploader;
		d.thumbnail = info.thumbnail;
		d.duration = info.duration;
		d.options = fSettings.Defaults(type);
		add.AddString("download", d.ToJson().Write().c_str());
	}
	_AddDownloads(&add);
}


void
MainWindow::_AddDownloads(BMessage* message)
{
	const char* text;
	int added = 0;
	for (int32 i = 0; message->FindString("download", i, &text) == B_OK; i++) {
		Json json;
		if (!Json::Parse(text, json))
			continue;
		fDownloads->Add(Download::FromJson(json));
		added++;
	}
	if (added == 0)
		return;
	fDownloads->Save();
	if (fYtDlpReady)
		fDownloads->Poll();   // starts them (else the next poll does)
	_RefreshDownloads();
	fTabs->Select(kTabQueue);
}


std::vector<int>
MainWindow::_SelectedDownloads() const
{
	std::vector<int> ids;
	BListView* list = fTabs->Selection() == kTabHistory ? fHistory : fQueue;
	int32 index;
	for (int32 i = 0; (index = list->CurrentSelection(i)) >= 0; i++)
		ids.push_back(static_cast<DownloadItem*>(list->ItemAt(index))->Id());
	return ids;
}


// Rebuild a list's rows only when its downloads change; otherwise just redraw
void
MainWindow::_SyncList(BListView* list, const std::vector<int>& ids)
{
	bool same = list->CountItems() == (int32)ids.size();
	for (int32 i = 0; same && i < list->CountItems(); i++)
		same = static_cast<DownloadItem*>(list->ItemAt(i))->Id() == ids[i];
	if (same) {
		list->Invalidate();
		return;
	}
	std::vector<int> selected;
	int32 index;
	for (int32 i = 0; (index = list->CurrentSelection(i)) >= 0; i++)
		selected.push_back(static_cast<DownloadItem*>(list->ItemAt(index))->Id());
	while (BListItem* item = list->RemoveItem((int32)0))
		delete item;
	for (size_t i = 0; i < ids.size(); i++) {
		list->AddItem(new DownloadItem(ids[i], &fDownloads->Items(), fThumbnails.get()));
		if (std::find(selected.begin(), selected.end(), ids[i]) != selected.end())
			list->Select(i, true);
	}
}


void
MainWindow::_RefreshDownloads()
{
	if (!fDownloads)
		return;
	std::vector<int> queue, history;
	BString filter = Trim(fFilter->Text());
	int32 type = -1;
	if (BMenuItem* marked = fTypeFilter->Menu()->FindMarked())
		marked->Message()->FindInt32("type", &type);
	for (const Download& d : fDownloads->Items()) {
		// failed and cancelled ones stay in the queue until removed or retried
		if (d.state != kStateDone) {
			queue.push_back(d.id);
			continue;
		}
		if (type >= 0 && d.options.type != type)
			continue;
		if (!filter.IsEmpty() && BString(d.title.c_str()).IFindFirst(filter) < 0
			&& BString(d.uploader.c_str()).IFindFirst(filter) < 0)
			continue;
		history.push_back(d.id);
	}
	// newest first in the history
	std::reverse(history.begin(), history.end());
	_SyncList(fQueue, queue);
	_SyncList(fHistory, history);

	BString label = B_TRANSLATE("Queue");
	int active = fDownloads->ActiveCount();
	if (active > 0)
		label << " (" << active << ")";
	if (label != fTabs->TabAt(kTabQueue)->Label()) {
		fTabs->TabAt(kTabQueue)->SetLabel(label);
		fTabs->Invalidate();
	}
	_UpdateButtons();
}


void
MainWindow::_UpdateButtons()
{
	bool results = fResults->CurrentSelection() >= 0;
	fAudioButton->SetEnabled(results);
	fVideoButton->SetEnabled(results);

	bool cancel = false, retry = false, startNow = false, any = false, done = false;
	for (int id : _SelectedDownloads()) {
		const Download* d = fDownloads ? fDownloads->Find(id) : NULL;
		if (d == NULL)
			continue;
		any = true;
		cancel |= d->Active();
		retry |= !d->Active();
		startNow |= d->state == kStateScheduled;
		done |= d->state == kStateDone && !d->files.empty();
	}
	fCancelButton->SetEnabled(cancel);
	fRetryButton->SetEnabled(retry);
	fStartNowButton->SetEnabled(startNow);
	fRemoveButton->SetEnabled(any);
	fLogButton->SetEnabled(any);
	fOpenButton->SetEnabled(done);
	fTrackerButton->SetEnabled(done);
	fTrashButton->SetEnabled(done);
	fAgainButton->SetEnabled(any);
	fHistoryRemoveButton->SetEnabled(any);

	if (BMenuBar* bar = KeyMenuBar()) {
		BMenu* downloads = bar->SubmenuAt(2);
		bool resultsTab = fTabs->Selection() == kTabResults;
		for (int32 i = 0; i < 3; i++)
			downloads->ItemAt(i)->SetEnabled(resultsTab && results);
		auto enable = [downloads](uint32 what, bool on) {
			for (int32 i = 0; i < downloads->CountItems(); i++) {
				BMenuItem* item = downloads->ItemAt(i);
				if (item->Message() != NULL && item->Message()->what == what)
					item->SetEnabled(on);
			}
		};
		enable(kMsgCancel, !resultsTab && cancel);
		enable(kMsgStartNow, !resultsTab && startNow);
		enable(kMsgRetry, !resultsTab && retry);
		enable(kMsgRemove, !resultsTab && any);
		enable(kMsgShowLog, !resultsTab && any);
		enable(kMsgOpenFile, !resultsTab && done);
		enable(kMsgShowInTracker, !resultsTab && done);
		enable(kMsgOpenPage, resultsTab ? results : any);
		enable(kMsgCopyLink, resultsTab ? results : any);
	}
}


void
MainWindow::_ActOnDownloads(uint32 what)
{
	for (int id : _SelectedDownloads()) {
		Download* d = fDownloads->Find(id);
		if (d == NULL)
			continue;
		switch (what) {
			case kMsgCancel:
				fDownloads->Cancel(id);
				break;
			case kMsgRetry:
				fDownloads->Retry(id);
				break;
			case kMsgStartNow:
				fDownloads->StartNow(id);
				break;
			case kMsgRemove: {
				auto log = fLogWindows.find(id);
				if (log != fLogWindows.end())
					log->second->PostMessage(B_QUIT_REQUESTED);
				fDownloads->Remove(id);
				break;
			}
			case kMsgOpenFile:
				if (!d->files.empty()) {
					entry_ref ref;
					if (get_ref_for_path(d->files.back().c_str(), &ref) == B_OK)
						be_roster->Launch(&ref);
				}
				break;
			case kMsgShowInTracker:
				if (!d->files.empty())
					ShowInTracker(d->files.back());
				break;
			case kMsgTrashFile:
				for (const std::string& file : d->files)
					MoveToTrash(file);
				fDownloads->Remove(id);
				break;
			case kMsgShowLog: {
				auto log = fLogWindows.find(id);
				if (log != fLogWindows.end()) {
					log->second->Activate();
					break;
				}
				LogWindow* window = new LogWindow(BMessenger(this), id,
					d->title.empty() ? d->url.c_str() : d->title.c_str());
				window->SetLog(d->log.c_str());
				fLogWindows[id] = window;
				window->Show();
				break;
			}
			case kMsgOpenPage:
				_OpenPage(d->url);
				break;
		}
	}
	if (fYtDlpReady)
		fDownloads->Poll();
	_RefreshDownloads();
}


void
MainWindow::_OpenPage(const std::string& url)
{
	BString scheme(url.c_str());
	int32 colon = scheme.FindFirst(':');
	if (colon <= 0)
		return;
	scheme.Truncate(colon);
	BString type("application/x-vnd.Be.URL.");
	type << scheme;
	const char* args[] = {url.c_str(), NULL};
	be_roster->Launch(type.String(), 1, const_cast<char**>(args));
}


void
MainWindow::_CopyText(const BString& text)
{
	if (!be_clipboard->Lock())
		return;
	be_clipboard->Clear();
	be_clipboard->Data()->AddData("text/plain", B_MIME_TYPE, text.String(), text.Length());
	be_clipboard->Commit();
	be_clipboard->Unlock();
	fLastClip = text;   // not offered back to us
}


// A link copied anywhere goes into the field, ready to look up (as UberTuber does)
void
MainWindow::_ClipboardChanged()
{
	if (!fSettings.watchClipboard || !be_clipboard->Lock())
		return;
	const char* data = NULL;
	ssize_t size = 0;
	BString text;
	if (be_clipboard->Data()->FindData("text/plain", B_MIME_TYPE, (const void**)&data, &size)
		== B_OK)
		text.SetTo(data, size);
	be_clipboard->Unlock();
	text.Trim();
	if (text.IsEmpty() || text == fLastClip || text.Length() > 2000
		|| !LooksLikeUrl(text.String()) || text.FindFirst("://") < 0)
		return;
	fLastClip = text;
	if (fLookup || text == fInput->Text())
		return;
	fInput->SetText(text);
}


void
MainWindow::_ApplySettings(const BMessage* archive)
{
	fSettings.Unarchive(archive);
	SaveSettings(fSettings);
}


static BString
TemplatesPath()
{
	BString path = SettingsDir();
	path << "/templates.json";
	return path;
}


void
MainWindow::_LoadTemplates()
{
	std::string text;
	if (!ReadTextFile(TemplatesPath(), text) || !LoadTemplates(text, fTemplates))
		fTemplates = DefaultTemplates();
}


void
MainWindow::_SaveTemplates()
{
	WriteTextFile(TemplatesPath(), SaveTemplates(fTemplates));
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgGo: {
			const char* text;
			if (message->FindString("text", &text) == B_OK)
				_Go(text);
			else
				_Go(fInput->Text());
			break;
		}
		case kMsgStop:
			_StopLookup();
			fResultsLabel->SetText(B_TRANSLATE("Stopped."));
			break;
		case kMsgFocusInput:
			fInput->MakeFocus();
			fInput->TextView()->SelectAll();
			break;
		case kMsgPasteAndGo: {
			BString text;
			if (be_clipboard->Lock()) {
				const char* data;
				ssize_t size;
				if (be_clipboard->Data()->FindData("text/plain", B_MIME_TYPE,
						(const void**)&data, &size) == B_OK)
					text.SetTo(data, size);
				be_clipboard->Unlock();
			}
			_Go(text);
			break;
		}
		case kMsgPoll: {
			if (!fYtDlpReady)
				fYtDlpReady = fYtDlp.Poll();
			if (fLookup && fLookup->Done())
				_LookupDone();
			if (fYtDlpReady && fDownloads->Poll())
				_RefreshDownloads();
			else if (fDownloads->ActiveCount() > 0)
				fQueue->Invalidate();
			if (fThumbnails->Poll()) {
				fResults->Invalidate();
				fQueue->Invalidate();
				fHistory->Invalidate();
			}
			for (auto& [id, window] : fLogWindows) {
				const Download* d = fDownloads->Find(id);
				if (d != NULL && d->state == kStateRunning) {
					BMessage update(kMsgShowLog);
					update.AddString("log", d->log.c_str());
					window->PostMessage(&update);
				}
			}
			break;
		}
		case kMsgSelectAll:
			if (fInput->TextView()->IsFocus()) {
				fInput->TextView()->SelectAll();
				break;
			}
			if (fTabs->Selection() == kTabResults)
				fResults->Select(0, fResults->CountItems() - 1);
			else if (fTabs->Selection() == kTabQueue)
				fQueue->Select(0, fQueue->CountItems() - 1);
			else
				fHistory->Select(0, fHistory->CountItems() - 1);
			_UpdateButtons();
			break;

		case kMsgResultSelected:
		case kMsgQueueSelected:
		case kMsgHistorySelected:
			_UpdateButtons();
			break;
		case kMsgResultInvoked:
			_Download(kTypeVideo, true);
			break;
		case kMsgDownloadVideo:
			_Download(kTypeVideo, fSettings.askOptions);
			break;
		case kMsgDownloadAudio:
			_Download(kTypeAudio, fSettings.askOptions);
			break;
		case kMsgDownloadCommand:
			_Download(kTypeCommand, true);
			break;
		case kMsgQuickVideo:
			_Download(kTypeVideo, false);
			break;
		case kMsgQuickAudio:
			_Download(kTypeAudio, false);
			break;
		case kMsgAddDownloads:
			_AddDownloads(message);
			break;

		case kMsgOpenPage:
		case kMsgCopyLink: {
			if (fTabs->Selection() == kTabResults) {
				std::vector<MediaInfo> selected = _SelectedResults();
				BString links;
				for (const MediaInfo& info : selected) {
					if (message->what == kMsgOpenPage)
						_OpenPage(info.url);
					links << (links.IsEmpty() ? "" : "\n") << info.url.c_str();
				}
				if (message->what == kMsgCopyLink && !links.IsEmpty())
					_CopyText(links);
			} else if (message->what == kMsgOpenPage)
				_ActOnDownloads(kMsgOpenPage);
			else {
				BString links;
				for (int id : _SelectedDownloads())
					if (const Download* d = fDownloads->Find(id))
						links << (links.IsEmpty() ? "" : "\n") << d->url.c_str();
				if (!links.IsEmpty())
					_CopyText(links);
			}
			break;
		}
		case kMsgCancel:
		case kMsgRetry:
		case kMsgStartNow:
		case kMsgRemove:
		case kMsgOpenFile:
		case kMsgShowInTracker:
		case kMsgTrashFile:
		case kMsgShowLog:
			if (fTabs->Selection() != kTabResults)
				_ActOnDownloads(message->what);
			break;
		case kMsgClearHistory:
			fDownloads->ClearHistory();
			_RefreshDownloads();
			break;
		case kMsgHistoryFilter: {
			_RefreshDownloads();
			break;
		}

		case kMsgShowSettings:
			if (fSettingsWindow == NULL) {
				fSettingsWindow = new SettingsWindow(BMessenger(this), fSettings);
				fSettingsWindow->Show();
			} else
				fSettingsWindow->Activate();
			break;
		case kMsgSettingsChanged: {
			BMessage archive;
			if (message->FindMessage("settings", &archive) == B_OK)
				_ApplySettings(&archive);
			break;
		}
		case kMsgShowTemplates:
			if (fTemplatesWindow == NULL) {
				fTemplatesWindow = new TemplatesWindow(BMessenger(this), fTemplates);
				fTemplatesWindow->Show();
			} else
				fTemplatesWindow->Activate();
			break;
		case kMsgTemplatesChanged: {
			const char* json;
			if (message->FindString("templates", &json) == B_OK
				&& LoadTemplates(json, fTemplates))
				_SaveTemplates();
			break;
		}
		case kMsgShowTerminal:
			if (fTerminalWindow == NULL) {
				fTerminalWindow = new TerminalWindow(BMessenger(this), fSettings, fTemplates);
				fTerminalWindow->Show();
			} else
				fTerminalWindow->Activate();
			break;
		case kMsgWindowClosed: {
			BWindow* window;
			if (message->FindPointer("window", (void**)&window) != B_OK)
				break;
			if (window == fSettingsWindow)
				fSettingsWindow = NULL;
			else if (window == fTemplatesWindow)
				fTemplatesWindow = NULL;
			else if (window == fTerminalWindow)
				fTerminalWindow = NULL;
			for (auto it = fLogWindows.begin(); it != fLogWindows.end(); ++it) {
				if (it->second == window) {
					fLogWindows.erase(it);
					break;
				}
			}
			break;
		}
		case kMsgWebsite:
			_OpenPage("https://github.com/idumych/powertube");
			break;
		case B_CLIPBOARD_CHANGED:
			_ClipboardChanged();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}
