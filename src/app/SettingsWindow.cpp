// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "SettingsWindow.h"

#include "Messages.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <TabView.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SettingsWindow"

enum {
	kMsgChanged = 'chgd',
	kMsgChoose = 'chse',
	kMsgDefaults = 'dflt',
	kMsgRevert = 'rvrt'
};


static BMenuField*
MenuOf(const char* name, const char* label, const char* const* labels, const char* const* values,
	int count)
{
	BPopUpMenu* menu = new BPopUpMenu(name);
	for (int i = 0; i < count; i++) {
		BMessage* message = new BMessage(kMsgChanged);
		message->AddString("value", values[i]);
		menu->AddItem(new BMenuItem(labels[i], message));
	}
	return new BMenuField(name, label, menu);
}


static void
Mark(BMenuField* field, const BString& value)
{
	BMenu* menu = field->Menu();
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		item->SetMarked(value == item->Message()->GetString("value", ""));
	}
	if (menu->FindMarked() == NULL && menu->CountItems() > 0)
		menu->ItemAt(0)->SetMarked(true);
}


static BString
Value(BMenuField* field)
{
	BMenuItem* item = field->Menu()->FindMarked();
	return item != NULL ? item->Message()->GetString("value", "") : "";
}


static BTextControl*
Text(const char* name, const char* label)
{
	BTextControl* control = new BTextControl(name, label, "", new BMessage(kMsgChanged));
	return control;
}


static BButton*
ChooseButton(const char* field)
{
	BMessage* message = new BMessage(kMsgChoose);
	message->AddString("field", field);
	return new BButton(BString("choose_") << field, B_TRANSLATE("Choose" B_UTF8_ELLIPSIS),
		message);
}


static BCheckBox*
Check(const char* name, const char* label)
{
	return new BCheckBox(name, label, new BMessage(kMsgChanged));
}


SettingsWindow::SettingsWindow(BMessenger target, const AppSettings& settings)
	:
	BWindow(BRect(0, 0, 500, 360), B_TRANSLATE("Settings"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE | B_ASYNCHRONOUS_CONTROLS
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fSettings(settings),
	fOriginal(settings),
	fPanel(NULL),
	fPanelTarget(NULL)
{
	fVideoFolder = Text("video", B_TRANSLATE("Videos:"));
	fAudioFolder = Text("audio", B_TRANSLATE("Music:"));
	fCommandFolder = Text("command", B_TRANSLATE("Commands:"));

	const char* counts[] = {"1", "2", "3", "4", "5"};
	fMaxRunning = MenuOf("maxRunning", B_TRANSLATE("Downloads at once:"), counts, counts, 5);
	const char* results[] = {"10", "25", "50", "100"};
	fSearchCount = MenuOf("searchCount", B_TRANSLATE("Search results:"), results, results, 4);
	fAskOptions = Check("ask", B_TRANSLATE("Show the download window before each download"));
	fIncognito = Check("incognito", B_TRANSLATE("Keep no history of finished downloads"));
	fWatchClipboard = Check("clipboard",
		B_TRANSLATE("Put links copied anywhere into the link field"));

	const char* qualityLabels[] = {B_TRANSLATE("Best"), "2160p", "1440p", "1080p", "720p",
		"480p", "360p", B_TRANSLATE("Smallest")};
	const char* qualities[] = {"0", "2160", "1440", "1080", "720", "480", "360", "worst"};
	fVideoQuality = MenuOf("quality", B_TRANSLATE("Video quality:"), qualityLabels, qualities, 8);
	const char* containerLabels[] = {B_TRANSLATE("As it comes"), "MP4", "WebM", "Matroska"};
	const char* containers[] = {"", "mp4", "webm", "mkv"};
	fContainer = MenuOf("container", B_TRANSLATE("Video container:"), containerLabels,
		containers, 4);
	const char* audioLabels[] = {B_TRANSLATE("As it comes"), "MP3", "M4A (AAC)", "Opus",
		"FLAC", "WAV"};
	const char* audioFormats[] = {"", "mp3", "m4a", "opus", "flac", "wav"};
	fAudioFormat = MenuOf("audioFormat", B_TRANSLATE("Audio format:"), audioLabels,
		audioFormats, 6);
	fSubtitles = Check("subtitles", B_TRANSLATE("Embed subtitles in videos"));
	fChapters = Check("chapters", B_TRANSLATE("Add chapters"));
	fSponsors = Check("sponsors", B_TRANSLATE("Cut out sponsored parts (SponsorBlock)"));
	fSponsorCategories = Text("categories", B_TRANSLATE("Parts to cut:"));
	fSponsorCategories->SetToolTip(B_TRANSLATE("SponsorBlock categories: sponsor, intro, "
		"outro, selfpromo, preview, filler, interaction, music_offtopic"));
	fFilename = Text("filename", B_TRANSLATE("File names:"));
	fFilename->SetToolTip(B_TRANSLATE("A yt-dlp output template, like "
		"%(uploader)s - %(title)s.%(ext)s"));

	const char* runtimeLabels[] = {"QuickJS", "Node.js", "Deno", "Bun",
		B_TRANSLATE("yt-dlp's choice")};
	const char* runtimes[] = {"quickjs", "node", "deno", "bun", ""};
	fRuntime = MenuOf("runtime", B_TRANSLATE("JavaScript for YouTube:"), runtimeLabels,
		runtimes, 5);
	fRemoteSolver = Check("remoteSolver",
		B_TRANSLATE("Let yt-dlp download YouTube's challenge solver from GitHub"));
	fRemoteSolver->SetToolTip(B_TRANSLATE("HaikuPorts' yt_dlp_ejs package is older than "
		"yt-dlp needs, so YouTube can give fewer formats. With this on, yt-dlp fetches the "
		"current solver from its GitHub releases once, keeps it in ~/.cache/yt-dlp and runs "
		"it in the JavaScript engine above."));
	fCookies = Text("cookies", B_TRANSLATE("Cookies file:"));
	fCookies->SetToolTip(B_TRANSLATE("A cookies.txt in Netscape format, for sites "
		"that need you to be signed in"));
	fRateLimit = Text("rate", B_TRANSLATE("Speed limit:"));
	fRateLimit->SetToolTip(B_TRANSLATE("Bytes per second, like 500K or 2M; "
		"empty means no limit"));
	fExtraArgs = Text("extra", B_TRANSLATE("More yt-dlp options:"));

	BView* general = new BView(B_TRANSLATE("General"), 0);
	BLayoutBuilder::Group<>(general, B_VERTICAL)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddTextControl(fVideoFolder, 0, 0)
			.Add(ChooseButton("video"), 2, 0)
			.AddTextControl(fAudioFolder, 0, 1)
			.Add(ChooseButton("audio"), 2, 1)
			.AddTextControl(fCommandFolder, 0, 2)
			.Add(ChooseButton("command"), 2, 2)
			.AddMenuField(fMaxRunning, 0, 3)
			.AddMenuField(fSearchCount, 0, 4)
		.End()
		.Add(fAskOptions)
		.Add(fWatchClipboard)
		.Add(fIncognito)
		.AddGlue();

	BView* downloads = new BView(B_TRANSLATE("Downloads"), 0);
	BLayoutBuilder::Group<>(downloads, B_VERTICAL)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddMenuField(fVideoQuality, 0, 0)
			.AddMenuField(fContainer, 0, 1)
			.AddMenuField(fAudioFormat, 0, 2)
			.AddTextControl(fFilename, 0, 3)
		.End()
		.Add(fSubtitles)
		.Add(fChapters)
		.Add(fSponsors)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddTextControl(fSponsorCategories, 0, 0)
		.End()
		.AddGlue();

	BView* tool = new BView("yt-dlp", 0);
	BLayoutBuilder::Group<>(tool, B_VERTICAL)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddMenuField(fRuntime, 0, 0)
		.End()
		.Add(fRemoteSolver)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddTextControl(fCookies, 0, 0)
			.Add(ChooseButton("cookies"), 2, 0)
			.AddTextControl(fRateLimit, 0, 1)
			.AddTextControl(fExtraArgs, 0, 2)
		.End()
		.AddGlue();

	BTabView* tabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	tabs->AddTab(general);
	tabs->AddTab(downloads);
	tabs->AddTab(tool);

	fRevert = new BButton("revert", B_TRANSLATE("Revert"), new BMessage(kMsgRevert));
	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(tabs)
		.AddGroup(B_HORIZONTAL)
			.Add(new BButton("defaults", B_TRANSLATE("Defaults"), new BMessage(kMsgDefaults)))
			.Add(fRevert)
			.AddGlue()
		.End();

	_Show(fSettings);
	fRevert->SetEnabled(false);
	CenterOnScreen();
}


SettingsWindow::~SettingsWindow()
{
	delete fPanel;
}


bool
SettingsWindow::QuitRequested()
{
	_Collect();
	_Send();
	BMessage closed(kMsgWindowClosed);
	closed.AddPointer("window", this);
	fTarget.SendMessage(&closed);
	return true;
}


void
SettingsWindow::_Show(const AppSettings& s)
{
	fVideoFolder->SetText(s.videoFolder);
	fAudioFolder->SetText(s.audioFolder);
	fCommandFolder->SetText(s.commandFolder);
	Mark(fMaxRunning, BString() << s.maxRunning);
	Mark(fSearchCount, BString() << s.searchCount);
	fAskOptions->SetValue(s.askOptions);
	fIncognito->SetValue(s.incognito);
	fWatchClipboard->SetValue(s.watchClipboard);
	Mark(fVideoQuality, s.video.worst ? BString("worst") : BString() << s.video.maxHeight);
	Mark(fContainer, s.video.container.c_str());
	Mark(fAudioFormat, s.audio.audioFormat.c_str());
	fSubtitles->SetValue(s.video.embedSubtitles);
	fChapters->SetValue(s.video.embedChapters);
	fSponsors->SetValue(!s.video.sponsorBlock.empty());
	fSponsorCategories->SetText(s.video.sponsorBlock.empty() ? "sponsor,selfpromo,interaction"
		: s.video.sponsorBlock.c_str());
	fFilename->SetText(s.video.filename.c_str());
	Mark(fRuntime, s.tool.jsRuntime.c_str());
	fRemoteSolver->SetValue(s.remoteSolver);
	fCookies->SetText(s.tool.cookiesFile.c_str());
	fRateLimit->SetText(s.tool.rateLimit.c_str());
	fExtraArgs->SetText(s.tool.extraArgs.c_str());
}


void
SettingsWindow::_Collect()
{
	AppSettings& s = fSettings;
	s.videoFolder = fVideoFolder->Text();
	s.audioFolder = fAudioFolder->Text();
	s.commandFolder = fCommandFolder->Text();
	s.maxRunning = atoi(Value(fMaxRunning));
	s.searchCount = atoi(Value(fSearchCount));
	s.askOptions = fAskOptions->Value() == B_CONTROL_ON;
	s.incognito = fIncognito->Value() == B_CONTROL_ON;
	s.watchClipboard = fWatchClipboard->Value() == B_CONTROL_ON;
	BString quality = Value(fVideoQuality);
	s.video.worst = quality == "worst";
	s.video.maxHeight = s.video.worst ? 0 : atoi(quality);
	s.video.container = Value(fContainer).String();
	s.audio.audioFormat = Value(fAudioFormat).String();
	s.video.embedSubtitles = fSubtitles->Value() == B_CONTROL_ON;
	s.video.embedChapters = fChapters->Value() == B_CONTROL_ON;
	std::string categories = BString(fSponsorCategories->Text()).Trim().String();
	s.video.sponsorBlock = fSponsors->Value() == B_CONTROL_ON ? categories : "";
	s.audio.sponsorBlock = s.video.sponsorBlock;
	std::string filename = BString(fFilename->Text()).Trim().String();
	s.video.filename = filename.empty() ? "%(title)s.%(ext)s" : filename;
	s.audio.filename = s.video.filename;
	s.tool.jsRuntime = Value(fRuntime).String();
	s.remoteSolver = fRemoteSolver->Value() == B_CONTROL_ON;
	s.tool.cookiesFile = BString(fCookies->Text()).Trim().String();
	s.tool.rateLimit = BString(fRateLimit->Text()).Trim().String();
	s.tool.extraArgs = BString(fExtraArgs->Text()).Trim().String();
}


void
SettingsWindow::_Send()
{
	BMessage changed(kMsgSettingsChanged);
	BMessage archive;
	fSettings.Archive(&archive);
	changed.AddMessage("settings", &archive);
	fTarget.SendMessage(&changed);
}


void
SettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgChanged:
			_Collect();
			_Send();
			fRevert->SetEnabled(true);
			break;
		case kMsgDefaults: {
			AppSettings defaults;
			defaults.frame = fSettings.frame;
			defaults.tab = fSettings.tab;
			fSettings = defaults;
			_Show(fSettings);
			_Send();
			fRevert->SetEnabled(true);
			break;
		}
		case kMsgRevert:
			fSettings = fOriginal;
			_Show(fSettings);
			_Send();
			fRevert->SetEnabled(false);
			break;
		case kMsgChoose: {
			BString field = message->GetString("field", "");
			fPanelTarget = field == "video" ? fVideoFolder : field == "audio" ? fAudioFolder
				: field == "command" ? fCommandFolder : fCookies;
			bool folder = fPanelTarget != fCookies;
			delete fPanel;
			fPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), NULL,
				folder ? B_DIRECTORY_NODE : B_FILE_NODE, false, NULL, NULL, true);
			fPanel->Window()->SetTitle(folder ? B_TRANSLATE("Choose a folder")
				: B_TRANSLATE("Choose a cookies file"));
			if (folder)
				fPanel->SetButtonLabel(B_DEFAULT_BUTTON, B_TRANSLATE("Choose"));
			BPath start(fPanelTarget->Text());
			if (!folder)
				start.GetParent(&start);
			if (start.InitCheck() == B_OK)
				fPanel->SetPanelDirectory(start.Path());
			fPanel->Show();
			break;
		}
		case B_REFS_RECEIVED: {
			entry_ref ref;
			if (fPanelTarget != NULL && message->FindRef("refs", &ref) == B_OK) {
				fPanelTarget->SetText(BPath(&ref).Path());
				_Collect();
				_Send();
				fRevert->SetEnabled(true);
			}
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}
