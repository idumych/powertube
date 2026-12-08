// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Command templates: named yt-dlp arguments, edited in place and saved as they change.
#pragma once

#include "Templates.h"

#include <Messenger.h>
#include <Window.h>

class BButton;
class BListView;
class BTextControl;
class BTextView;

class TemplatesWindow : public BWindow {
public:
	TemplatesWindow(BMessenger target, const std::vector<CommandTemplate>& templates);
	bool QuitRequested() override;
	void MessageReceived(BMessage* message) override;

private:
	void _FillList();
	void _ShowSelected();
	void _StoreEdits();
	void _Send();

	BMessenger fTarget;
	std::vector<CommandTemplate> fTemplates;
	int32 fShown;
	BListView* fList;
	BTextControl* fName;
	BTextView* fArgs;
	BButton* fDelete;
};
