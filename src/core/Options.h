// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// How to download something, and the yt-dlp command lines that do it. No Haiku headers.
#pragma once

#include "Json.h"

#include <ctime>
#include <string>
#include <vector>

enum DownloadType { kTypeVideo = 0, kTypeAudio = 1, kTypeCommand = 2 };

// Per download: what the download window shows
struct DownloadOptions {
	DownloadType type = kTypeVideo;
	std::string formatId;          // a format picked from the list; "" = by quality
	int maxHeight = 0;             // video quality when no format is picked; 0 = best
	bool worst = false;            // the smallest instead
	std::string container;         // video: mp4, webm, mkv; "" = as it comes
	std::string audioFormat;       // audio: mp3, m4a, opus, flac, wav; "" = as it comes
	std::string outputDir;
	std::string filename = "%(title)s.%(ext)s";
	bool embedSubtitles = false;
	std::string subtitleLanguages = "en.*";
	bool embedChapters = true;
	bool splitChapters = false;
	bool saveThumbnail = false;    // as a file next to it
	bool embedThumbnail = false;   // in the file (audio covers)
	bool embedMetadata = true;
	std::string sponsorBlock;      // categories to cut out, "sponsor,selfpromo"; "" = none
	std::string cutStart;          // download only this part: "1:00" .. "2:30"
	std::string cutEnd;
	std::string command;           // kTypeCommand: the yt-dlp arguments (a template)
	std::string title;             // renames it (file name and title tag); "" = as is
	std::string author;            // sets the artist tag; "" = as is

	Json ToJson() const;
	static DownloadOptions FromJson(const Json& json);
};

// For every yt-dlp run, from the settings
struct ToolSettings {
	// how to run yt-dlp: the bundled zipapp is {"python3", "<dir>/yt-dlp"}
	std::vector<std::string> command = {"yt-dlp"};
	std::string jsRuntime = "auto";      // --js-runtimes: "auto" = whichever of
	                                     // QuickJS, Node.js, Deno, Bun is installed;
	                                     // "" = yt-dlp's default (Deno only)
	std::string quickjsPath;             // a qjs PowerTube brings (Renku arm64); "" = none
	std::string cookiesFile;
	std::string rateLimit;               // "2M"; "" = no limit
	std::string extraArgs;               // added to every download
};

// Marker lines PowerTube asks yt-dlp to print, read back by ParseOutputLine()
extern const char* const kProgressPrefix;   // "PT "
extern const char* const kDonePrefix;       // "PTDONE "

// The download command: progress as JSON lines, the final path on a PTDONE line
std::vector<std::string> DownloadArgs(const DownloadOptions& options, const std::string& url,
	const ToolSettings& tool);
// What yt-dlp knows about a link or search (-J), playlists flat
std::vector<std::string> InfoArgs(const std::string& target, const ToolSettings& tool);

// yt-dlp's versions are dates, "2026.12.06", nightlies "2026.12.06.231512":
// <0, 0, >0 as a is older, the same, newer than b. "" (unknown) is oldest.
int CompareVersions(const std::string& a, const std::string& b);
// The version from `yt-dlp --version`'s output; "" if it isn't one
std::string ParseVersion(const std::string& output);

// A link as it is; anything else becomes a search of up to `count` results
bool LooksLikeUrl(const std::string& text);
std::string SearchTarget(const std::string& text, int count = 25);

// Split a command line as a shell would: quotes, backslashes; no expansion
std::vector<std::string> SplitArgs(const std::string& line);
// The reverse, for showing a command: quotes only where needed
std::string JoinArgs(const std::vector<std::string>& args);
// A freedesktop Trash record (Linux, VitruvianOS): the contents of
// info/<name>.trashinfo for a file moved to files/<name>
std::string TrashInfo(const std::string& originalPath, time_t when);

// "1:02:03", "62:03", "3723" -> seconds; -1 if it's not a time
double ParseTime(const std::string& text);
