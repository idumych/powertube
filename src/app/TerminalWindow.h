// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Terminal: runs yt-dlp with any options and shows what it prints. LogWindow: a
// download's own output.
#pragma once

#include "Process.h"
#include "Settings.h"
#include "Templates.h"

#include <Messenger.h>
#include <Window.h>

#include <memory>

class BButton;
class BMessageRunner;
class BTextControl;
class BTextView;

class TerminalWindow : public BWindow {
public:
	TerminalWindow(BMessenger target, const AppSettings& settings,
		const std::vector<CommandTemplate>& templates);
	~TerminalWindow() override;
	bool QuitRequested() override;
	void MessageReceived(BMessage* message) override;

private:
	void _Run();
	void _Append(const std::string& text);
	void _Finished();

	BMessenger fTarget;
	AppSettings fSettings;
	std::vector<CommandTemplate> fTemplates;
	std::unique_ptr<Job> fJob;
	BMessageRunner* fPoll;
	BTextControl* fArgs;
	BButton* fRun;
	BTextView* fOutput;
};

class LogWindow : public BWindow {
public:
	LogWindow(BMessenger target, int id, const char* title);
	bool QuitRequested() override;
	void MessageReceived(BMessage* message) override;
	void SetLog(const char* log);

private:
	BMessenger fTarget;
	BTextView* fText;
};
