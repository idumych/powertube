// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "App.h"

#include "MainWindow.h"
#include "Messages.h"

#if defined(__HAIKU__) || defined(APP_VOS)
#include <AboutWindow.h>
#else
#include <Alert.h>
#endif
#include <Catalog.h>
#include <File.h>
#include <Path.h>
#include <String.h>

#include <cstdio>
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
	const char* description = B_TRANSLATE("Downloads videos and music from YouTube and "
		"the many other sites yt-dlp knows.");
#if defined(__HAIKU__) || defined(APP_VOS)
	// R1/beta6 and V\OS have BAboutWindow in their private headers (the Makefile adds them)
	BAboutWindow* about = new BAboutWindow(APP_TITLE, APP_SIGNATURE);
	about->AddDescription(description);
	// not AddCopyright(): it adds "All Rights Reserved", wrong for an MIT app
	about->AddExtraInfo(B_TRANSLATE("© 2026 the PowerTube contributors\nMIT licence\n\n"
		"Downloads are done by yt-dlp, with QuickJS and ffmpeg."));
	about->Show();
#else
	BString text;
	text << "PowerTube\n\n" << description << "\n\n©2026 the PowerTube contributors";
	BAlert* alert = new BAlert(B_TRANSLATE("About"), text, B_TRANSLATE("OK"));
	alert->SetShortcut(0, B_ESCAPE);
	alert->Go(NULL);
#endif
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
main(int argc, char** argv)
{
	// answered here, so they never reach a running PowerTube as a search
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
			printf("Usage: powertube [LINK | SEARCH WORDS]\n"
				"Opens PowerTube (or the running one) and looks up the link or the search.\n"
				"  -h, --help     show this and quit\n"
				"      --version  show the version and quit\n");
			return 0;
		}
		if (strcmp(argv[i], "--version") == 0) {
			printf("PowerTube 0.1.1\n");
			return 0;
		}
	}
	App app;
	app.Run();
	return 0;
}
