// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#include "App.h"

#include "MainWindow.h"
#include "Messages.h"

#include <Alert.h>
#include <Catalog.h>
#include <File.h>
#include <Path.h>
#include <String.h>

#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


App::App()
	:
	BApplication(APP_SIGNATURE),
	fWindow(NULL)
{
}


void
App::ReadyToRun()
{
	fWindow = new MainWindow();
	fWindow->Show();
	if (!fPendingLink.IsEmpty()) {
		BMessage go(kMsgGo);
		go.AddString("text", fPendingLink);
		fWindow->PostMessage(&go);
		fPendingLink = "";
	}
}


// `PowerTube LINK` (also from a running instance), or a search
void
App::ArgvReceived(int32 argc, char** argv)
{
	BString text;
	for (int32 i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--") == 0)
			continue;
		if (!text.IsEmpty())
			text << " ";
		text << argv[i];
	}
	if (text.IsEmpty())
		return;
	if (fWindow == NULL) {
		fPendingLink = text;
		return;
	}
	BMessage go(kMsgGo);
	go.AddString("text", text);
	fWindow->PostMessage(&go);
	fWindow->Activate();
}


// Internet shortcut files (Tracker's bookmarks): their META:url attribute
void
App::RefsReceived(BMessage* message)
{
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BFile file(&ref, B_READ_ONLY);
		BString url;
		if (file.ReadAttrString("META:url", &url) == B_OK && !url.IsEmpty()) {
			char* args[] = {(char*)"PowerTube", (char*)url.String(), NULL};
			ArgvReceived(2, args);
		}
	}
}


void
App::AboutRequested()
{
	// shortcut: a BAlert, as BAboutWindow isn't in R1/beta6's public headers
	BAlert* alert = new BAlert(B_TRANSLATE("About"),
		B_TRANSLATE("Power Tube 0.1.0\n\n"
			"Downloads videos and music from YouTube and the many other sites "
			"yt-dlp knows.\n\n"
			"©2026 the Power Tube contributors\nMIT licence"),
		B_TRANSLATE("OK"));
	alert->SetShortcut(0, B_ESCAPE);
	alert->Go(NULL);
}


void
App::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case B_SILENT_RELAUNCH:
			if (fWindow != NULL)
				fWindow->Activate();
			break;
		default:
			BApplication::MessageReceived(message);
	}
}


int
main()
{
	App app;
	app.Run();
	return 0;
}
