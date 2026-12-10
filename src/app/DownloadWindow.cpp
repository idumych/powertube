// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "DownloadWindow.h"

#include "MenuFields.h"
#include "Messages.h"
#include "Queue.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <RadioButton.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DownloadWindow"

enum {
	kMsgType = 'type',
	kMsgQuality = 'qual',
	kMsgChooseFolder = 'chfd',
	kMsgTemplate = 'tmpl',
	kMsgToggle = 'togl',
	kMsgSubmit = 'sbmt',
	kMsgLookupPoll = 'lkpl'
};

static const int kHeights[] = {2160, 1440, 1080, 720, 480, 360, 240};


DownloadWindow::DownloadWindow(BMessenger target, const std::vector<MediaInfo>& entries,
	DownloadType type, const AppSettings& settings,
	const std::vector<CommandTemplate>& templates, const std::string& listTitle)
	:
	BWindow(BRect(0, 0, 480, 400), B_TRANSLATE("Download"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE | B_ASYNCHRONOUS_CONTROLS
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fEntries(entries),
	fSettings(settings),
	fTemplates(templates),
	fType(type),
	fPoll(NULL),
	fFolderPanel(NULL)
{
	fVideoRadio = new BRadioButton("video", B_TRANSLATE("Video"), new BMessage(kMsgType));
	fAudioRadio = new BRadioButton("audio", B_TRANSLATE("Audio"), new BMessage(kMsgType));
	fCommandRadio = new BRadioButton("command", B_TRANSLATE("Command"),
		new BMessage(kMsgType));

	fSummary = new BStringView("summary", "");
	fSummary->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	BFont bold(be_bold_font);
	fSummary->SetFont(&bold);
	BString summary;
	if (entries.size() == 1)
		summary = entries[0].title.empty() ? entries[0].url.c_str() : entries[0].title.c_str();
	else if (!listTitle.empty())
		summary.SetToFormat(B_TRANSLATE("%d items from “%s”"), (int)entries.size(),
			listTitle.c_str());
	else
		summary.SetToFormat(B_TRANSLATE("%d items"), (int)entries.size());
	fSummary->SetText(summary);
	fSummary->SetToolTip(summary);

	fTitle = new BTextControl("title", B_TRANSLATE("Title:"),
		entries.size() == 1 ? entries[0].title.c_str() : "", NULL);
	fAuthor = new BTextControl("author", B_TRANSLATE("Author:"),
		entries.size() == 1 ? entries[0].uploader.c_str() : "", NULL);

	fQualityMenu = new BPopUpMenu("quality");
	fQuality = new BMenuField("quality", B_TRANSLATE("Quality:"), fQualityMenu);
	fContainer = ContainerField(B_TRANSLATE("Container:"), kMsgToggle);
	fAudioFormat = AudioFormatField(B_TRANSLATE("Format:"), kMsgToggle);

	fFolder = new BTextControl("folder", B_TRANSLATE("Save in:"), "", NULL);
	BButton* chooseFolder = new BButton("chooseFolder",
		B_TRANSLATE("Choose" B_UTF8_ELLIPSIS), new BMessage(kMsgChooseFolder));

	fSubtitles = new BCheckBox("subtitles", B_TRANSLATE("Embed subtitles"),
		new BMessage(kMsgToggle));
	fSubtitleLanguages = new BTextControl("languages", B_TRANSLATE("Languages:"), "", NULL);
	fSubtitleLanguages->SetToolTip(B_TRANSLATE("Language codes, separated by commas; "
		"en.* means every kind of English"));
	fChapters = new BCheckBox("chapters", B_TRANSLATE("Add chapters"), NULL);
	fSplitChapters = new BCheckBox("split", B_TRANSLATE("Split by chapters"), NULL);
	fSaveThumbnail = new BCheckBox("saveThumbnail", B_TRANSLATE("Save the picture"), NULL);
	fEmbedThumbnail = new BCheckBox("embedThumbnail", B_TRANSLATE("Add the picture as cover"),
		NULL);
	fMetadata = new BCheckBox("metadata", B_TRANSLATE("Add title and artist tags"), NULL);
	fSponsors = new BCheckBox("sponsors", B_TRANSLATE("Cut out sponsored parts (SponsorBlock)"),
		NULL);
	fCut = new BCheckBox("cut", B_TRANSLATE("Only the part from"), new BMessage(kMsgToggle));
	fCutStart = new BTextControl("cutStart", NULL, "0:00", NULL);
	fCutEnd = new BTextControl("cutEnd", B_TRANSLATE("to"), "", NULL);
	fCutStart->SetModificationMessage(new BMessage(kMsgToggle));
	fCutEnd->SetModificationMessage(new BMessage(kMsgToggle));
	fSize = new BStringView("size", "");
	fSize->SetExplicitMinSize(BSize(10, B_SIZE_UNSET));
	fSize->SetExplicitPreferredSize(BSize(10, B_SIZE_UNSET));
	fCutEnd->SetToolTip(B_TRANSLATE("Minutes:seconds or hours:minutes:seconds; "
		"empty means to the end"));
	if (entries.size() == 1 && entries[0].duration > 0)
		fCutEnd->SetText(DurationString(entries[0].duration).c_str());

	BPopUpMenu* templateMenu = new BPopUpMenu(B_TRANSLATE("Templates"));
	for (size_t i = 0; i < fTemplates.size(); i++) {
		BMessage* message = new BMessage(kMsgTemplate);
		message->AddInt32("index", i);
		templateMenu->AddItem(new BMenuItem(fTemplates[i].name.c_str(), message));
	}
	fTemplate = new BMenuField("template", B_TRANSLATE("Template:"), templateMenu);
	fCommand = new BTextView("command");
	fCommand->SetFontAndColor(be_fixed_font);
	fCommand->SetWordWrap(true);
	fCommand->SetExplicitMinSize(BSize(B_SIZE_UNSET, be_fixed_font->Size() * 5));
	if (!fTemplates.empty()) {
		templateMenu->ItemAt(0)->SetMarked(true);
		fCommand->SetText(fTemplates[0].args.c_str());
	}

	fSchedule = new BCheckBox("schedule", B_TRANSLATE("Start at"), new BMessage(kMsgToggle));
	fStartTime = new BTextControl("startTime", NULL, "", NULL);
	fStartTime->SetToolTip(B_TRANSLATE("A time of day, like 23:30; tomorrow if it has passed"));
	{
		time_t later = time(NULL) + 3600;
		struct tm local;
		localtime_r(&later, &local);
		char text[16];
		strftime(text, sizeof(text), "%H:%M", &local);
		fStartTime->SetText(text);
	}
	fError = new BStringView("error", "");
	fError->SetHighColor(ui_color(B_FAILURE_COLOR));
	// a long yt-dlp error is cut off (the tooltip has it all), not widening the window
	fError->SetExplicitMinSize(BSize(10, B_SIZE_UNSET));
	fError->SetExplicitPreferredSize(BSize(10, B_SIZE_UNSET));
	BButton* cancel = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_QUIT_REQUESTED));
	fDownloadButton = new BButton("download", B_TRANSLATE("Download"),
		new BMessage(kMsgSubmit));

	fMediaGroup = new BView("media", 0);
	BLayoutBuilder::Group<>(fMediaGroup, B_VERTICAL, B_USE_SMALL_SPACING)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.AddTextControl(fTitle, 0, 0)
			.AddTextControl(fAuthor, 0, 1)
			.AddMenuField(fQuality, 0, 2)
			.AddMenuField(fContainer, 0, 3)
			.AddMenuField(fAudioFormat, 0, 4)
		.End()
		.Add(fSize)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fSubtitles)
			.Add(fSubtitleLanguages)
		.End()
		.AddGrid(B_USE_DEFAULT_SPACING, 0)
			.Add(fChapters, 0, 0)
			.Add(fSplitChapters, 1, 0)
			.Add(fSaveThumbnail, 0, 1)
			.Add(fEmbedThumbnail, 1, 1)
			.Add(fMetadata, 0, 2)
		.End()
		.Add(fSponsors)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fCut)
			.Add(fCutStart)
			.Add(fCutEnd)
		.End();

	fCommandGroup = new BView("commandGroup", 0);
	BLayoutBuilder::Group<>(fCommandGroup, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(fTemplate)
		.Add(new BScrollView("commandScroll", fCommand, 0, false, true));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fSummary)
		.AddGroup(B_HORIZONTAL)
			.Add(fVideoRadio)
			.Add(fAudioRadio)
			.Add(fCommandRadio)
			.AddGlue()
		.End()
		.Add(fMediaGroup)
		.Add(fCommandGroup)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fFolder)
			.Add(chooseFolder)
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fSchedule)
			.Add(fStartTime)
			.AddGlue()
		.End()
		.Add(fError)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancel)
			.Add(fDownloadButton)
		.End();

	SetDefaultButton(fDownloadButton);
	// the command box is as wide as the video options, so switching keeps the width
	fCommandGroup->SetExplicitMinSize(BSize(fMediaGroup->PreferredSize().width,
		B_SIZE_UNSET));
	_SetType(type);
	CenterOnScreen();

	// a single search or playlist entry comes without its formats: ask for them
	if (entries.size() == 1 && entries[0].formats.empty())
		_LookupFormats();
}


DownloadWindow::~DownloadWindow()
{
	delete fPoll;
	delete fFolderPanel;
}


void
DownloadWindow::_SetType(DownloadType type)
{
	fType = type;
	fVideoRadio->SetValue(type == kTypeVideo);
	fAudioRadio->SetValue(type == kTypeAudio);
	fCommandRadio->SetValue(type == kTypeCommand);
	DownloadOptions defaults = fSettings.Defaults(type);
	_FillFromOptions(defaults);
	_FillQualityMenu();

	// IsHidden(view) asks about the view itself, not its (maybe hidden) window
	auto show = [](BView* view, bool visible) {
		if (visible && view->IsHidden(view))
			view->Show();
		else if (!visible && !view->IsHidden(view))
			view->Hide();
	};
	bool video = type == kTypeVideo;
	show(fMediaGroup, type != kTypeCommand);
	show(fCommandGroup, type == kTypeCommand);
	show(fContainer, video);
	show(fAudioFormat, type == kTypeAudio);
	show(fSubtitles, video);
	show(fSubtitleLanguages, video);
	fSubtitles->SetEnabled(video);
	fSubtitleLanguages->SetEnabled(video && fSubtitles->Value() == B_CONTROL_ON);
	bool single = fEntries.size() == 1;
	fTitle->SetEnabled(single);
	fAuthor->SetEnabled(single);
	fCutStart->SetEnabled(fCut->Value() == B_CONTROL_ON);
	fCutEnd->SetEnabled(fCut->Value() == B_CONTROL_ON);
	fStartTime->SetEnabled(fSchedule->Value() == B_CONTROL_ON);
	// fit what the type shows
	BSize preferred = GetLayout()->PreferredSize();
	ResizeTo(std::max(Bounds().Width(), preferred.width), preferred.height);
}


void
DownloadWindow::_FillFromOptions(const DownloadOptions& o)
{
	fFolder->SetText(o.outputDir.c_str());
	MarkChoice(fContainer, o.container.c_str());
	MarkChoice(fAudioFormat, o.audioFormat.c_str());
	fSubtitles->SetValue(o.embedSubtitles);
	fSubtitleLanguages->SetText(o.subtitleLanguages.c_str());
	fChapters->SetValue(o.embedChapters);
	fSplitChapters->SetValue(o.splitChapters);
	fSaveThumbnail->SetValue(o.saveThumbnail);
	fEmbedThumbnail->SetValue(o.embedThumbnail);
	fMetadata->SetValue(o.embedMetadata);
	fSponsors->SetValue(!o.sponsorBlock.empty());
}


// "Best", "Up to 1080p"... then each format of a single video, best first
void
DownloadWindow::_FillQualityMenu()
{
	while (BMenuItem* item = fQualityMenu->RemoveItem((int32)0))
		delete item;
	DownloadOptions defaults = fSettings.Defaults(fType);
	auto add = [this](const char* label, int height, bool worst, const char* format) {
		BMessage* message = new BMessage(kMsgQuality);
		message->AddInt32("height", height);
		message->AddBool("worst", worst);
		message->AddString("format", format);
		BMenuItem* item = new BMenuItem(label, message);
		fQualityMenu->AddItem(item);
		return item;
	};
	// with a single video's formats known, each choice says what it would fetch, and
	// heights that would fetch the same as a higher one are left out, as YTDLnis does
	const bool known = fEntries.size() == 1 && !fEntries[0].formats.empty();
	auto sized = [this, known](const char* name, int height, bool worst) {
		BString label(name);
		if (!known)
			return label;
		DownloadOptions o = fSettings.Defaults(fType);
		o.type = fType;
		o.maxHeight = height;
		o.worst = worst;
		o.formatId = "";
		FormatChoice c = ChooseFormats(fEntries[0].formats, o, fEntries[0].duration);
		if (c.size > 0) {
			label << "  (" << (c.exact ? "" : B_TRANSLATE("about ")) << SizeString(c.size).c_str()
				<< ")";
		}
		return label;
	};
	add(sized(B_TRANSLATE("Best"), 0, false), 0, false, "")->SetMarked(true);
	add(sized(B_TRANSLATE("Smallest"), 0, true), 0, true, "");
	if (fType == kTypeVideo) {
		std::string previous;
		if (known) {
			DownloadOptions o;
			FormatChoice best = ChooseFormats(fEntries[0].formats, o, fEntries[0].duration);
			if (best.video != nullptr)
				previous = best.video->id;
		}
		for (int height : kHeights) {
			if (known) {
				DownloadOptions o;
				o.maxHeight = height;
				FormatChoice c = ChooseFormats(fEntries[0].formats, o, fEntries[0].duration);
				std::string id = c.video != nullptr ? c.video->id : "";
				if (id == previous || c.video == nullptr || c.video->height > height)
					continue;
				previous = id;
			}
			BString name;
			name.SetToFormat(B_TRANSLATE("Up to %dp"), height);
			BMenuItem* item = add(sized(name, height, false), height, false, "");
			if (height == defaults.maxHeight)
				item->SetMarked(true);
		}
	}
	if (fEntries.size() == 1 && !fEntries[0].formats.empty()) {
		fQualityMenu->AddSeparatorItem();
		std::vector<MediaFormat> formats = fType == kTypeAudio
			? AudioFormats(fEntries[0].formats) : VideoFormats(fEntries[0].formats);
		for (const MediaFormat& f : formats)
			add(FormatMenuLabel(f, fEntries[0].formats, fEntries[0].duration).c_str(), 0, false,
				f.id.c_str());
	} else if (fLookup) {
		fQualityMenu->AddSeparatorItem();
		BMenuItem* waiting = new BMenuItem(B_TRANSLATE("Looking up the formats"
			B_UTF8_ELLIPSIS), NULL);
		waiting->SetEnabled(false);
		fQualityMenu->AddItem(waiting);
	}
	if (defaults.worst)
		fQualityMenu->ItemAt(1)->SetMarked(true);
	_UpdateSize();
}


DownloadOptions
DownloadWindow::_CurrentOptions()
{
	DownloadOptions o = fSettings.Defaults(fType);
	o.type = fType;
	BMenuItem* quality = fQualityMenu->FindMarked();
	if (quality != NULL && quality->Message() != NULL) {
		o.maxHeight = quality->Message()->GetInt32("height", 0);
		o.worst = quality->Message()->GetBool("worst", false);
		o.formatId = quality->Message()->GetString("format", "");
	}
	o.audioFormat = ChoiceValue(fAudioFormat).String();
	o.cutStart = o.cutEnd = "";
	if (fCut->Value() == B_CONTROL_ON) {
		o.cutStart = fCutStart->Text();
		o.cutEnd = fCutEnd->Text();
	}
	return o;
}


// "Download size: about 45.2 MB (1080p VP9 + Opus)", as YTDLnis shows before it starts
void
DownloadWindow::_UpdateSize()
{
	if (fType == kTypeCommand) {
		fSize->SetText("");
		return;
	}
	DownloadOptions o = _CurrentOptions();
	long long total = 0;
	bool exact = true;
	std::string what;
	for (const MediaInfo& info : fEntries) {
		if (info.formats.empty()) {
			total = 0;
			break;
		}
		FormatChoice c = ChooseFormats(info.formats, o, info.duration);
		if (c.size == 0) {
			total = 0;
			break;
		}
		total += c.size;
		exact &= c.exact;
		if (fEntries.size() == 1)
			what = c.Label();
	}
	BString text;
	if (total > 0) {
		text << B_TRANSLATE("Download size:") << " " << (exact ? "" : B_TRANSLATE("about "))
			<< SizeString(total).c_str();
		if (!what.empty())
			text << "  (" << what.c_str() << ")";
	} else if (fLookup)
		text = B_TRANSLATE("Download size: looking up the formats" B_UTF8_ELLIPSIS);
	else if (fEntries.size() > 1)
		text = B_TRANSLATE("Download size: each video's shows in the queue once it starts");
	else
		text = B_TRANSLATE("Download size: not known");
	fSize->SetText(text);
	fSize->SetToolTip(text);
}


void
DownloadWindow::_LookupFormats()
{
	fLookup = std::make_unique<Job>();
	fLookup->SetKeepOutput(true);
	fLookup->Start(InfoArgs(fEntries[0].url, fSettings.Tool()));
	BMessage poll(kMsgLookupPoll);
	fPoll = new BMessageRunner(BMessenger(this), &poll, 300000);
	_FillQualityMenu();
}


void
DownloadWindow::_FormatsArrived()
{
	std::string output = fLookup->Output();
	fLookup.reset();
	delete fPoll;
	fPoll = NULL;
	std::vector<MediaInfo> entries;
	std::string listTitle, error;
	if (ParseLookupOutput(output, entries, listTitle, error) && entries.size() == 1) {
		// keep the address and picture we had; take everything else
		MediaInfo info = entries[0];
		info.url = fEntries[0].url;
		if (info.thumbnail.empty())
			info.thumbnail = fEntries[0].thumbnail;
		fEntries[0] = info;
		if (BString(fTitle->Text()).IsEmpty())
			fTitle->SetText(info.title.c_str());
	} else {
		// the qualities still work; say why there's no list of formats
		BString text(B_TRANSLATE("No list of formats"));
		if (!error.empty())
			text << ": " << error.c_str();
		fError->SetText(text);
		fError->SetToolTip(text);
	}
	_FillQualityMenu();
}


static time_t
NextTimeOfDay(const char* text)
{
	int hour, minute;
	if (sscanf(text, "%d:%d", &hour, &minute) != 2 || hour < 0 || hour > 23 || minute < 0
		|| minute > 59)
		return 0;
	time_t now = time(NULL);
	struct tm local;
	localtime_r(&now, &local);
	local.tm_hour = hour;
	local.tm_min = minute;
	local.tm_sec = 0;
	time_t at = mktime(&local);
	if (at <= now)
		at += 24 * 3600;
	return at;
}


bool
DownloadWindow::_Collect(DownloadOptions& o, time_t& startAt)
{
	o = fSettings.Defaults(fType);
	o.type = fType;
	o.outputDir = fFolder->Text();
	startAt = 0;
	if (fSchedule->Value() == B_CONTROL_ON) {
		startAt = NextTimeOfDay(fStartTime->Text());
		if (startAt == 0) {
			fError->SetText(B_TRANSLATE("Type the start time as hours:minutes, like 23:30."));
			fStartTime->MakeFocus();
			return false;
		}
	}
	if (fType == kTypeCommand) {
		o.command = fCommand->Text();
		return true;
	}
	BMenuItem* quality = fQualityMenu->FindMarked();
	if (quality != NULL && quality->Message() != NULL) {
		o.maxHeight = quality->Message()->GetInt32("height", 0);
		o.worst = quality->Message()->GetBool("worst", false);
		o.formatId = quality->Message()->GetString("format", "");
	}
	o.container = ChoiceValue(fContainer).String();
	o.audioFormat = ChoiceValue(fAudioFormat).String();
	o.embedSubtitles = fType == kTypeVideo && fSubtitles->Value() == B_CONTROL_ON;
	o.subtitleLanguages = fSubtitleLanguages->Text();
	o.embedChapters = fChapters->Value() == B_CONTROL_ON;
	o.splitChapters = fSplitChapters->Value() == B_CONTROL_ON;
	o.saveThumbnail = fSaveThumbnail->Value() == B_CONTROL_ON;
	o.embedThumbnail = fEmbedThumbnail->Value() == B_CONTROL_ON;
	o.embedMetadata = fMetadata->Value() == B_CONTROL_ON;
	if (fSponsors->Value() == B_CONTROL_ON) {
		if (o.sponsorBlock.empty())
			o.sponsorBlock = "sponsor,selfpromo,interaction";
	} else
		o.sponsorBlock.clear();
	if (fCut->Value() == B_CONTROL_ON) {
		double from = BString(fCutStart->Text()).Trim().IsEmpty() ? 0
			: ParseTime(fCutStart->Text());
		double to = BString(fCutEnd->Text()).Trim().IsEmpty() ? 1e12
			: ParseTime(fCutEnd->Text());
		if (from < 0 || to < 0 || to <= from) {
			fError->SetText(B_TRANSLATE("The part to download needs a start before its end, "
				"like 1:30 to 2:45."));
			fCutStart->MakeFocus();
			return false;
		}
		o.cutStart = BString(fCutStart->Text()).Trim().String();
		o.cutEnd = BString(fCutEnd->Text()).Trim().String();
	}
	if (fEntries.size() == 1) {
		// only what was changed: an unchanged title keeps yt-dlp's file name template
		if (fEntries[0].title != fTitle->Text())
			o.title = BString(fTitle->Text()).Trim().String();
		if (fEntries[0].uploader != fAuthor->Text())
			o.author = BString(fAuthor->Text()).Trim().String();
	}
	return true;
}


void
DownloadWindow::_Submit()
{
	DownloadOptions options;
	time_t startAt;
	if (!_Collect(options, startAt))
		return;
	BMessage add(kMsgAddDownloads);
	for (const MediaInfo& info : fEntries) {
		Download d;
		d.url = info.url;
		d.title = options.title.empty() ? info.title : options.title;
		d.uploader = info.uploader;
		d.thumbnail = info.thumbnail;
		d.duration = info.duration;
		d.options = options;
		if (startAt > 0) {
			d.state = kStateScheduled;
			d.startAt = startAt;
		}
		add.AddString("download", d.ToJson().Write().c_str());
	}
	fTarget.SendMessage(&add);
	Quit();
}


void
DownloadWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgType:
			_SetType(fAudioRadio->Value() == B_CONTROL_ON ? kTypeAudio
				: fCommandRadio->Value() == B_CONTROL_ON ? kTypeCommand : kTypeVideo);
			break;
		case kMsgToggle:
			fSubtitleLanguages->SetEnabled(fType == kTypeVideo
				&& fSubtitles->Value() == B_CONTROL_ON);
			fCutStart->SetEnabled(fCut->Value() == B_CONTROL_ON);
			fCutEnd->SetEnabled(fCut->Value() == B_CONTROL_ON);
			fStartTime->SetEnabled(fSchedule->Value() == B_CONTROL_ON);
			fError->SetText("");
			_UpdateSize();
			break;
		case kMsgQuality:
			_UpdateSize();
			break;
		case kMsgTemplate: {
			int32 index = message->GetInt32("index", -1);
			if (index >= 0 && index < (int32)fTemplates.size())
				fCommand->SetText(fTemplates[index].args.c_str());
			break;
		}
		case kMsgChooseFolder: {
			if (fFolderPanel == NULL) {
				fFolderPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), NULL,
					B_DIRECTORY_NODE, false, NULL, NULL, true);
				fFolderPanel->Window()->SetTitle(B_TRANSLATE("Save in"));
				fFolderPanel->SetButtonLabel(B_DEFAULT_BUTTON, B_TRANSLATE("Choose"));
			}
			fFolderPanel->SetPanelDirectory(fFolder->Text());
			fFolderPanel->Show();
			break;
		}
		case B_REFS_RECEIVED: {
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK)
				fFolder->SetText(BPath(&ref).Path());
			break;
		}
		case kMsgLookupPoll:
			if (fLookup && fLookup->Done())
				_FormatsArrived();
			break;
		case kMsgSubmit:
			_Submit();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}
