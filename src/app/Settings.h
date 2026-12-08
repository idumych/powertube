// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// The app's settings: a flattened BMessage in
// B_USER_SETTINGS_DIRECTORY/PowerTube/settings (Haiku HIG). The download list and the
// command templates are JSON files next to it.
#pragma once

#include "Options.h"

#include <Message.h>
#include <Rect.h>
#include <String.h>

struct AppSettings {
	// folders
	BString videoFolder;
	BString audioFolder;
	BString commandFolder;
	// downloading
	DownloadOptions video;          // defaults for video downloads
	DownloadOptions audio;          // defaults for audio downloads
	int32 maxRunning = 2;
	bool askOptions = true;         // show the download window first
	bool incognito = false;         // keep no history
	bool watchClipboard = true;
	int32 searchCount = 25;
	// yt-dlp
	ToolSettings tool;
	bool remoteSolver = true;       // --remote-components ejs:github: HaikuPorts'
	                                // yt_dlp_ejs lags behind yt-dlp
	// windows
	BRect frame;                    // invalid = first run, centre it
	int32 tab = 0;

	AppSettings();                  // defaults
	void Archive(BMessage* into) const;
	void Unarchive(const BMessage* from);
	// The settings as yt-dlp gets them
	ToolSettings Tool() const;
	DownloadOptions Defaults(DownloadType type) const;
};

BString SettingsDir();              // created if missing
BString CacheDir();                 // the thumbnails, created if missing
void LoadSettings(AppSettings& settings);
void SaveSettings(const AppSettings& settings);
bool ReadTextFile(const BString& path, std::string& text);
bool WriteTextFile(const BString& path, const std::string& text);   // atomically
