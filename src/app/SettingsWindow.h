// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Settings, applied as they change (Haiku HIG), with Defaults and Revert.
#pragma once

#include "Settings.h"

#include <Messenger.h>
#include <Window.h>

class BButton;
class BCheckBox;
class BFilePanel;
class BMenuField;
class BTextControl;

class SettingsWindow : public BWindow {
public:
	SettingsWindow(BMessenger target, const AppSettings& settings);
	~SettingsWindow() override;
	bool QuitRequested() override;
	void MessageReceived(BMessage* message) override;

private:
	void _Show(const AppSettings& settings);
	void _Collect();
	void _Send();

	BMessenger fTarget;
	AppSettings fSettings;
	AppSettings fOriginal;
	BFilePanel* fPanel;
	BTextControl* fPanelTarget;

	BTextControl* fVideoFolder;
	BTextControl* fAudioFolder;
	BTextControl* fCommandFolder;
	BMenuField* fMaxRunning;
	BCheckBox* fAskOptions;
	BCheckBox* fIncognito;
	BCheckBox* fWatchClipboard;
	BMenuField* fSearchCount;
	BMenuField* fVideoQuality;
	BMenuField* fContainer;
	BMenuField* fAudioFormat;
	BCheckBox* fSubtitles;
	BCheckBox* fChapters;
	BCheckBox* fSponsors;
	BTextControl* fSponsorCategories;
	BTextControl* fFilename;
	BMenuField* fRuntime;
	BCheckBox* fRemoteSolver;
	BTextControl* fCookies;
	BTextControl* fRateLimit;
	BTextControl* fExtraArgs;
	BButton* fRevert;
};
