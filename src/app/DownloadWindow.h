// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// How to download what was picked: video, audio or a command; quality or a format;
// folder; subtitles, chapters, cover, sponsors cut out, only a part; when to start.
#pragma once

#include "Media.h"
#include "Options.h"
#include "Process.h"
#include "Settings.h"
#include "Templates.h"

#include <Messenger.h>
#include <Window.h>

#include <memory>

class BButton;
class BCheckBox;
class BFilePanel;
class BMenuField;
class BMessageRunner;
class BPopUpMenu;
class BRadioButton;
class BStringView;
class BTextControl;
class BTextView;

class DownloadWindow : public BWindow {
public:
	DownloadWindow(BMessenger target, const std::vector<MediaInfo>& entries, DownloadType type,
		const AppSettings& settings, const std::vector<CommandTemplate>& templates,
		const std::string& listTitle);
	~DownloadWindow() override;
	void MessageReceived(BMessage* message) override;

private:
	void _SetType(DownloadType type);
	void _FillQualityMenu();
	DownloadOptions _CurrentOptions();   // what the controls say, without checks
	void _UpdateSize();
	void _FillFromOptions(const DownloadOptions& options);
	bool _Collect(DownloadOptions& options, time_t& startAt);
	void _LookupFormats();
	void _FormatsArrived();
	void _Submit();

	BMessenger fTarget;
	std::vector<MediaInfo> fEntries;
	AppSettings fSettings;
	std::vector<CommandTemplate> fTemplates;
	DownloadType fType;
	std::unique_ptr<Job> fLookup;
	BMessageRunner* fPoll;
	BFilePanel* fFolderPanel;

	BRadioButton* fVideoRadio;
	BRadioButton* fAudioRadio;
	BRadioButton* fCommandRadio;
	BStringView* fSummary;
	BStringView* fSize;
	BTextControl* fTitle;
	BTextControl* fAuthor;
	BMenuField* fQuality;
	BPopUpMenu* fQualityMenu;
	BMenuField* fContainer;
	BMenuField* fAudioFormat;
	BTextControl* fFolder;
	BCheckBox* fSubtitles;
	BTextControl* fSubtitleLanguages;
	BCheckBox* fChapters;
	BCheckBox* fSplitChapters;
	BCheckBox* fSaveThumbnail;
	BCheckBox* fEmbedThumbnail;
	BCheckBox* fMetadata;
	BCheckBox* fSponsors;
	BCheckBox* fCut;
	BTextControl* fCutStart;
	BTextControl* fCutEnd;
	BMenuField* fTemplate;
	BTextView* fCommand;
	BView* fMediaGroup;
	BView* fCommandGroup;
	BCheckBox* fSchedule;
	BTextControl* fStartTime;
	BStringView* fError;
	BButton* fDownloadButton;
};
