// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#include "Templates.h"

#include "Json.h"


std::vector<CommandTemplate>
DefaultTemplates()
{
	return {
		{"Best video and sound", "-f \"bv*+ba/b\" -o \"%(title)s.%(ext)s\""},
		{"Video with every sound track",
			"-f \"bv*+mergeall[vcodec=none]\" --audio-multistreams -o \"%(title)s.%(ext)s\""},
		{"Sound as MP3 with cover",
			"-x --audio-format mp3 --audio-quality 0 --embed-thumbnail --embed-metadata"
			" -o \"%(title)s.%(ext)s\""},
		{"Subtitles only", "--skip-download --write-subs --write-auto-subs --sub-langs \"en.*\""},
		{"Live stream from the start", "--live-from-start --wait-for-video 60"},
		{"Playlist into its own folder",
			"-o \"%(playlist_title)s/%(playlist_index)03d %(title)s.%(ext)s\""},
	};
}


std::string
SaveTemplates(const std::vector<CommandTemplate>& templates)
{
	Json list = Json::Array();
	for (const CommandTemplate& t : templates) {
		Json item = Json::Object();
		item.Set("name", t.name);
		item.Set("args", t.args);
		list.Push(item);
	}
	return list.Write();
}


bool
LoadTemplates(const std::string& text, std::vector<CommandTemplate>& templates)
{
	Json list;
	if (!Json::Parse(text, list) || !list.IsArray())
		return false;
	templates.clear();
	for (const Json& item : list.Items())
		if (!item.Str("name").empty())
			templates.push_back({item.Str("name"), item.Str("args")});
	return true;
}
