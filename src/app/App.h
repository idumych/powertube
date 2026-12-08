// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#pragma once

#include <Application.h>
#include <String.h>

class MainWindow;

class App : public BApplication {
public:
	App();
	void ReadyToRun() override;
	void ArgvReceived(int32 argc, char** argv) override;
	void RefsReceived(BMessage* message) override;
	void AboutRequested() override;
	void MessageReceived(BMessage* message) override;

private:
	MainWindow* fWindow;
	BString fPendingLink;
};
