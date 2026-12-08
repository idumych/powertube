// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "YtDlp.h"

#include "Options.h"

#include <Application.h>
#include <Catalog.h>
#include <Entry.h>
#include <Path.h>
#include <Roster.h>

#include <climits>
#include <mutex>
#include <unistd.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "YtDlp"


static std::mutex sLock;
static std::vector<std::string> sCommand = {"yt-dlp"};
static std::string sDescription;


static void
Choose(const std::vector<std::string>& command, const std::string& description)
{
	std::lock_guard<std::mutex> lock(sLock);
	sCommand = command;
	sDescription = description;
}


std::vector<std::string>
YtDlpCommand()
{
	std::lock_guard<std::mutex> lock(sLock);
	return sCommand;
}


std::string
YtDlpDescription()
{
	std::lock_guard<std::mutex> lock(sLock);
	return sDescription;
}


// Where the packages put it: next to the app (Haiku: apps/PowerTube/, the AppImage:
// usr/bin/), or /usr/share/powertube on VitruvianOS, whose .deb keeps the app at
// /system/apps/PowerTube. "" if there's none (a build run from its folder).
static std::string
BundledPath()
{
	std::vector<std::string> candidates;
	app_info info;
	BEntry app;
	BPath folder;
	if (be_app != NULL && be_app->GetAppInfo(&info) == B_OK && app.SetTo(&info.ref) == B_OK
		&& BPath(&app).GetParent(&folder) == B_OK)
		candidates.push_back(std::string(folder.Path()) + "/yt-dlp");
#ifndef __HAIKU__
	char exe[PATH_MAX];
	ssize_t length = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
	if (length > 0) {
		std::string self(exe, length);
		candidates.push_back(self.substr(0, self.rfind('/')) + "/yt-dlp");
	}
	candidates.push_back("/usr/share/powertube/yt-dlp");
#endif
	for (const std::string& path : candidates)
		if (BEntry(path.c_str()).Exists())
			return path;
	return "";
}


std::string
BundledQuickJs()
{
	static std::string path = [] {
		app_info info;
		BEntry app;
		BPath folder;
		if (be_app == NULL || be_app->GetAppInfo(&info) != B_OK || app.SetTo(&info.ref) != B_OK
			|| BPath(&app).GetParent(&folder) != B_OK)
			return std::string();
		folder.Append("qjs");
		return BEntry(folder.Path()).Exists() ? std::string(folder.Path()) : std::string();
	}();
	return path;
}


static std::vector<std::string>
BundledCommand(const std::string& path)
{
	// run through python3: the zipapp's "#!/usr/bin/env" line has no /usr/bin on Haiku
	return {"python3", path};
}


void
YtDlpChooser::Start()
{
	fBundled = BundledPath();
	if (!fBundled.empty()) {
		Choose(BundledCommand(fBundled), "yt-dlp (PowerTube's own)");
		fBundledJob = std::make_unique<Job>();
		fBundledJob->SetKeepOutput(true);
		std::vector<std::string> args = BundledCommand(fBundled);
		args.push_back("--version");
		fBundledJob->Start(args);
	}
	fSystemJob = std::make_unique<Job>();
	fSystemJob->SetKeepOutput(true);
	fSystemJob->Start({"yt-dlp", "--version"});
}


bool
YtDlpChooser::Poll()
{
	if (fDecided || (fBundledJob && !fBundledJob->Done()) || !fSystemJob->Done())
		return false;
	fDecided = true;
	std::string bundled = fBundledJob ? ParseVersion(fBundledJob->Output()) : "";
	std::string system = ParseVersion(fSystemJob->Output());
	fBundledJob.reset();
	fSystemJob.reset();

	// the installed one only if it's newer (or ours doesn't run, e.g. no python3)
	if (!system.empty() && CompareVersions(system, bundled) > 0)
		Choose({"yt-dlp"}, "yt-dlp " + system + " " + B_TRANSLATE("(installed on the system)"));
	else if (!fBundled.empty())
		Choose(BundledCommand(fBundled), (bundled.empty() ? std::string("yt-dlp")
			: "yt-dlp " + bundled) + " " + B_TRANSLATE("(PowerTube's own)"));
	else
		Choose({"yt-dlp"}, B_TRANSLATE("yt-dlp: none found"));
	return true;
}
