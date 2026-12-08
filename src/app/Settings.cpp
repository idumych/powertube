// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Settings.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>

#include <cstdio>


static BString
HomeSubfolder(const char* name)
{
	BPath path;
	if (find_directory(B_USER_DIRECTORY, &path) != B_OK)
		path.SetTo("/boot/home");
	path.Append(name);
	return path.Path();
}


AppSettings::AppSettings()
{
	videoFolder = HomeSubfolder("Videos");
	audioFolder = HomeSubfolder("Music");
	commandFolder = HomeSubfolder("Downloads");
	video.type = kTypeVideo;
	audio.type = kTypeAudio;
	audio.audioFormat = "mp3";
	audio.embedThumbnail = true;
	audio.embedChapters = false;
}


static void
ArchiveOptions(BMessage* into, const char* name, const DownloadOptions& options)
{
	into->AddString(name, options.ToJson().Write().c_str());
}


static void
UnarchiveOptions(const BMessage* from, const char* name, DownloadOptions& options)
{
	const char* text;
	Json json;
	if (from->FindString(name, &text) == B_OK && Json::Parse(text, json))
		options = DownloadOptions::FromJson(json);
}


void
AppSettings::Archive(BMessage* into) const
{
	into->AddString("videoFolder", videoFolder);
	into->AddString("audioFolder", audioFolder);
	into->AddString("commandFolder", commandFolder);
	ArchiveOptions(into, "video", video);
	ArchiveOptions(into, "audio", audio);
	into->AddInt32("maxRunning", maxRunning);
	into->AddBool("askOptions", askOptions);
	into->AddBool("incognito", incognito);
	into->AddBool("watchClipboard", watchClipboard);
	into->AddInt32("searchCount", searchCount);
	into->AddString("jsRuntime", tool.jsRuntime.c_str());
	into->AddString("cookiesFile", tool.cookiesFile.c_str());
	into->AddString("rateLimit", tool.rateLimit.c_str());
	into->AddString("extraArgs", tool.extraArgs.c_str());
	into->AddBool("remoteSolver", remoteSolver);
	into->AddRect("frame", frame);
	into->AddInt32("tab", tab);
}


void
AppSettings::Unarchive(const BMessage* from)
{
	videoFolder = from->GetString("videoFolder", videoFolder);
	audioFolder = from->GetString("audioFolder", audioFolder);
	commandFolder = from->GetString("commandFolder", commandFolder);
	UnarchiveOptions(from, "video", video);
	UnarchiveOptions(from, "audio", audio);
	video.type = kTypeVideo;
	audio.type = kTypeAudio;
	maxRunning = from->GetInt32("maxRunning", maxRunning);
	if (maxRunning < 1 || maxRunning > 5)
		maxRunning = 2;
	askOptions = from->GetBool("askOptions", askOptions);
	incognito = from->GetBool("incognito", incognito);
	watchClipboard = from->GetBool("watchClipboard", watchClipboard);
	searchCount = from->GetInt32("searchCount", searchCount);
	tool.jsRuntime = from->GetString("jsRuntime", tool.jsRuntime.c_str());
	tool.cookiesFile = from->GetString("cookiesFile", "");
	tool.rateLimit = from->GetString("rateLimit", "");
	tool.extraArgs = from->GetString("extraArgs", "");
	remoteSolver = from->GetBool("remoteSolver", remoteSolver);
	frame = from->GetRect("frame", BRect());
	tab = from->GetInt32("tab", 0);
}


ToolSettings
AppSettings::Tool() const
{
	ToolSettings result = tool;
	if (remoteSolver) {
		if (!result.extraArgs.empty())
			result.extraArgs += " ";
		result.extraArgs += "--remote-components ejs:github";
	}
	return result;
}


DownloadOptions
AppSettings::Defaults(DownloadType type) const
{
	DownloadOptions options = type == kTypeAudio ? audio : video;
	options.type = type;
	if (type == kTypeAudio)
		options.outputDir = audioFolder.String();
	else if (type == kTypeVideo)
		options.outputDir = videoFolder.String();
	else
		options.outputDir = commandFolder.String();
	return options;
}


BString
SettingsDir()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path, true) != B_OK)
		path.SetTo("/boot/home/config/settings");
	path.Append("PowerTube");
	create_directory(path.Path(), 0755);
	return path.Path();
}


BString
CacheDir()
{
	// ~/config/cache can be missing, and ~/config itself is read-only (packagefs):
	// then the thumbnails go in the temporary folder
	BPath path;
	if (find_directory(B_USER_CACHE_DIRECTORY, &path, true) == B_OK) {
		path.Append("PowerTube/thumbnails");
		if (create_directory(path.Path(), 0755) == B_OK)
			return path.Path();
	}
	if (find_directory(B_SYSTEM_TEMP_DIRECTORY, &path) != B_OK)
		path.SetTo("/tmp");
	path.Append("PowerTube-thumbnails");
	create_directory(path.Path(), 0755);
	return path.Path();
}


void
LoadSettings(AppSettings& settings)
{
	BFile file(BString(SettingsDir()).Append("/settings"), B_READ_ONLY);
	BMessage archive;
	if (file.InitCheck() == B_OK && archive.Unflatten(&file) == B_OK)
		settings.Unarchive(&archive);
}


void
SaveSettings(const AppSettings& settings)
{
	BMessage archive;
	settings.Archive(&archive);
	std::string data(archive.FlattenedSize(), '\0');
	if (archive.Flatten(&data[0], data.size()) != B_OK)
		return;
	// a new file renamed over the old one, so a crash can't leave half a file
	BString path = SettingsDir();
	path << "/settings";
	WriteTextFile(path, data);
}


bool
ReadTextFile(const BString& path, std::string& text)
{
	BFile file(path, B_READ_ONLY);
	off_t size;
	if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK)
		return false;
	text.resize(size);
	return file.Read(&text[0], size) == size;
}


bool
WriteTextFile(const BString& path, const std::string& text)
{
	BString temp = path;
	temp << ".new";
	{
		BFile file(temp, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
		if (file.InitCheck() != B_OK
			|| file.Write(text.data(), text.size()) != (ssize_t)text.size())
			return false;
		file.Sync();
	}
	return rename(temp.String(), path.String()) == 0;
}
