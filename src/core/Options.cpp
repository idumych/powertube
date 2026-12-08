// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Options.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>


const char* const kProgressPrefix = "PT ";
const char* const kDonePrefix = "PTDONE ";


Json
DownloadOptions::ToJson() const
{
	Json j = Json::Object();
	j.Set("type", (int)type);
	j.Set("format", formatId);
	j.Set("maxHeight", maxHeight);
	j.Set("worst", worst);
	j.Set("container", container);
	j.Set("audioFormat", audioFormat);
	j.Set("outputDir", outputDir);
	j.Set("filename", filename);
	j.Set("embedSubtitles", embedSubtitles);
	j.Set("subtitleLanguages", subtitleLanguages);
	j.Set("embedChapters", embedChapters);
	j.Set("splitChapters", splitChapters);
	j.Set("saveThumbnail", saveThumbnail);
	j.Set("embedThumbnail", embedThumbnail);
	j.Set("embedMetadata", embedMetadata);
	j.Set("sponsorBlock", sponsorBlock);
	j.Set("cutStart", cutStart);
	j.Set("cutEnd", cutEnd);
	j.Set("command", command);
	j.Set("title", title);
	j.Set("author", author);
	return j;
}


DownloadOptions
DownloadOptions::FromJson(const Json& j)
{
	DownloadOptions o;
	int type = (int)j.Num("type", kTypeVideo);
	o.type = type == kTypeAudio ? kTypeAudio : type == kTypeCommand ? kTypeCommand : kTypeVideo;
	o.formatId = j.Str("format");
	o.maxHeight = (int)j.Num("maxHeight");
	o.worst = j.Bool("worst");
	o.container = j.Str("container");
	o.audioFormat = j.Str("audioFormat");
	o.outputDir = j.Str("outputDir");
	o.filename = j.Str("filename", o.filename);
	o.embedSubtitles = j.Bool("embedSubtitles");
	o.subtitleLanguages = j.Str("subtitleLanguages", o.subtitleLanguages);
	o.embedChapters = j.Bool("embedChapters", o.embedChapters);
	o.splitChapters = j.Bool("splitChapters");
	o.saveThumbnail = j.Bool("saveThumbnail");
	o.embedThumbnail = j.Bool("embedThumbnail");
	o.embedMetadata = j.Bool("embedMetadata", o.embedMetadata);
	o.sponsorBlock = j.Str("sponsorBlock");
	o.cutStart = j.Str("cutStart");
	o.cutEnd = j.Str("cutEnd");
	o.command = j.Str("command");
	o.title = j.Str("title");
	o.author = j.Str("author");
	return o;
}


static void
AddToolArgs(std::vector<std::string>& args, const ToolSettings& tool)
{
	std::string quickjs = tool.quickjsPath.empty() ? "quickjs" : "quickjs:" + tool.quickjsPath;
	if (tool.jsRuntime == "auto") {
		for (const std::string& runtime : {quickjs, std::string("node"), std::string("deno"),
				std::string("bun")}) {
			args.push_back("--js-runtimes");
			args.push_back(runtime);
		}
	} else if (tool.jsRuntime == "quickjs") {
		args.push_back("--js-runtimes");
		args.push_back(quickjs);
	} else if (!tool.jsRuntime.empty()) {
		args.push_back("--js-runtimes");
		args.push_back(tool.jsRuntime);
	}
	if (!tool.cookiesFile.empty()) {
		args.push_back("--cookies");
		args.push_back(tool.cookiesFile);
	}
}


// yt-dlp output templates treat % specially; file names can't hold a slash
static std::string
FilenameFor(const std::string& title)
{
	std::string out;
	for (char c : title) {
		if (c == '%')
			out += "%%";
		else if (c == '/')
			out += '-';
		else
			out += c;
	}
	return out + ".%(ext)s";
}


// the replacement side of --replace-in-metadata is a regular expression template
static std::string
RegexReplacement(const std::string& text)
{
	std::string out;
	for (char c : text) {
		if (c == '\\')
			out += "\\\\";
		else
			out += c;
	}
	return out;
}


static std::string
VideoSelector(const DownloadOptions& o)
{
	if (!o.formatId.empty()) {
		// a picture-only format gets the best sound added
		return o.formatId + "+ba/" + o.formatId;
	}
	if (o.worst)
		return "wv*+wa/w";
	if (o.maxHeight > 0) {
		std::string h = std::to_string(o.maxHeight);
		return "bv*[height<=" + h + "]+ba/b[height<=" + h + "]/bv*+ba/b";
	}
	return "bv*+ba/b";
}


std::vector<std::string>
DownloadArgs(const DownloadOptions& o, const std::string& url, const ToolSettings& tool)
{
	std::vector<std::string> args = tool.command;
	args.insert(args.end(), {"--newline", "--progress",
		"--no-quiet", "--color", "never", "--progress-template",
		std::string("download:") + kProgressPrefix + "%(progress)j",
		"--print", std::string("after_move:") + kDonePrefix + "%(filepath)s"});
	AddToolArgs(args, tool);
	if (!o.outputDir.empty()) {
		args.push_back("-P");
		args.push_back(o.outputDir);
	}

	if (o.type == kTypeCommand) {
		for (const std::string& a : SplitArgs(o.command))
			args.push_back(a);
	} else {
		if (!o.title.empty()) {
			args.push_back("-o");
			args.push_back(FilenameFor(o.title));
			args.push_back("--replace-in-metadata");
			args.push_back("title");
			args.push_back("(?s)^.*$");
			args.push_back(RegexReplacement(o.title));
		} else if (!o.filename.empty()) {
			args.push_back("-o");
			args.push_back(o.filename);
		}
		if (!o.author.empty()) {
			// --embed-metadata takes the artist from artist, else uploader
			args.push_back("--replace-in-metadata");
			args.push_back("artist,uploader");
			args.push_back("(?s)^.*$");
			args.push_back(RegexReplacement(o.author));
		}
		if (o.type == kTypeAudio) {
			args.push_back("-f");
			args.push_back(o.formatId.empty() ? (o.worst ? "wa/w" : "ba/b") : o.formatId);
			args.push_back("-x");
			if (!o.audioFormat.empty()) {
				args.push_back("--audio-format");
				args.push_back(o.audioFormat);
				args.push_back("--audio-quality");
				args.push_back("0");
			}
		} else {
			args.push_back("-f");
			args.push_back(VideoSelector(o));
			if (!o.container.empty()) {
				args.push_back("--merge-output-format");
				args.push_back(o.container);
				args.push_back("--remux-video");
				args.push_back(o.container);
			}
			if (o.embedSubtitles) {
				args.push_back("--embed-subs");
				args.push_back("--sub-langs");
				args.push_back(o.subtitleLanguages.empty() ? "en.*" : o.subtitleLanguages);
			}
		}
		if (o.embedChapters)
			args.push_back("--embed-chapters");
		if (o.splitChapters) {
			args.push_back("--split-chapters");
			args.push_back("-o");
			args.push_back("chapter:%(title)s - %(section_number)02d %(section_title)s.%(ext)s");
		}
		if (o.saveThumbnail)
			args.push_back("--write-thumbnail");
		if (o.embedThumbnail)
			args.push_back("--embed-thumbnail");
		if (o.embedMetadata)
			args.push_back("--embed-metadata");
		if (!o.sponsorBlock.empty()) {
			args.push_back("--sponsorblock-remove");
			args.push_back(o.sponsorBlock);
		}
		if (!o.cutStart.empty() || !o.cutEnd.empty()) {
			args.push_back("--download-sections");
			args.push_back("*" + (o.cutStart.empty() ? std::string("0") : o.cutStart) + "-"
				+ (o.cutEnd.empty() ? std::string("inf") : o.cutEnd));
		}
	}
	if (!tool.rateLimit.empty()) {
		args.push_back("--limit-rate");
		args.push_back(tool.rateLimit);
	}
	for (const std::string& a : SplitArgs(tool.extraArgs))
		args.push_back(a);
	if (!url.empty()) {
		args.push_back("--");
		args.push_back(url);
	}
	return args;
}


std::vector<std::string>
InfoArgs(const std::string& target, const ToolSettings& tool)
{
	std::vector<std::string> args = tool.command;
	args.insert(args.end(), {"-J", "--flat-playlist", "--no-warnings", "--color", "never"});
	AddToolArgs(args, tool);
	args.push_back("--");
	args.push_back(target);
	return args;
}


static std::vector<long>
VersionParts(const std::string& version)
{
	std::vector<long> parts;
	size_t start = 0;
	while (start < version.size()) {
		size_t dot = version.find('.', start);
		parts.push_back(strtol(version.substr(start, dot - start).c_str(), NULL, 10));
		if (dot == std::string::npos)
			break;
		start = dot + 1;
	}
	return parts;
}


int
CompareVersions(const std::string& a, const std::string& b)
{
	std::vector<long> pa = VersionParts(a), pb = VersionParts(b);
	for (size_t i = 0; i < std::max(pa.size(), pb.size()); i++) {
		long x = i < pa.size() ? pa[i] : -1;
		long y = i < pb.size() ? pb[i] : -1;
		if (x != y)
			return x < y ? -1 : 1;
	}
	return 0;
}


std::string
ParseVersion(const std::string& output)
{
	std::string line = output.substr(0, output.find('\n'));
	while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
		line.pop_back();
	if (line.empty() || !isdigit((unsigned char)line[0]))
		return "";
	for (char c : line)
		if (!isdigit((unsigned char)c) && c != '.')
			return "";
	return line;
}


bool
LooksLikeUrl(const std::string& text)
{
	if (text.empty() || text.find_first_of(" \t\n") != std::string::npos)
		return false;
	if (text.find("://") != std::string::npos || text.compare(0, 4, "www.") == 0)
		return true;
	// youtu.be/xyz, example.com/video
	size_t slash = text.find('/');
	size_t dot = text.find('.');
	return dot != std::string::npos && slash != std::string::npos && dot < slash && dot > 0;
}


static std::string
Trim(const std::string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n");
	size_t b = s.find_last_not_of(" \t\r\n");
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}


std::string
SearchTarget(const std::string& input, int count)
{
	std::string text = Trim(input);
	if (LooksLikeUrl(text)) {
		if (text.find("://") == std::string::npos)
			text = "https://" + text;
		return text;
	}
	// yt-dlp's own search prefixes pass through ("ytsearch5:", "scsearch:")
	size_t colon = text.find(':');
	if (colon != std::string::npos && text.find("search") != std::string::npos
		&& text.find("search") < colon && text.find(' ') > colon)
		return text;
	return "ytsearch" + std::to_string(count) + ":" + text;
}


std::vector<std::string>
SplitArgs(const std::string& line)
{
	std::vector<std::string> args;
	std::string current;
	bool inArg = false;
	char quote = 0;
	for (size_t i = 0; i < line.size(); i++) {
		char c = line[i];
		if (quote == '\'') {
			if (c == '\'')
				quote = 0;
			else
				current += c;
		} else if (quote == '"') {
			if (c == '"')
				quote = 0;
			else if (c == '\\' && i + 1 < line.size() && strchr("\"\\$`", line[i + 1])) {
				current += line[++i];
			} else
				current += c;
		} else if (c == '\'' || c == '"') {
			quote = c;
			inArg = true;
		} else if (c == '\\' && i + 1 < line.size()) {
			if (line[i + 1] == '\n')
				i++;
			else {
				current += line[++i];
				inArg = true;
			}
		} else if (isspace((unsigned char)c)) {
			if (inArg) {
				args.push_back(current);
				current.clear();
				inArg = false;
			}
		} else {
			current += c;
			inArg = true;
		}
	}
	if (inArg)
		args.push_back(current);
	return args;
}


std::string
JoinArgs(const std::vector<std::string>& args)
{
	std::string line;
	for (const std::string& a : args) {
		if (!line.empty())
			line += ' ';
		bool plain = !a.empty();
		for (char c : a)
			if (!isalnum((unsigned char)c) && strchr("-_./:=,+%@", c) == NULL)
				plain = false;
		if (plain) {
			line += a;
			continue;
		}
		line += '\'';
		for (char c : a) {
			if (c == '\'')
				line += "'\\''";
			else
				line += c;
		}
		line += '\'';
	}
	return line;
}


std::string
TrashInfo(const std::string& originalPath, time_t when)
{
	// Path= is URL-encoded except for the unreserved characters and "/"
	std::string path;
	for (unsigned char c : originalPath) {
		if (isalnum(c) || strchr("-_.~/", c) != NULL)
			path += (char)c;
		else {
			char hex[4];
			snprintf(hex, sizeof(hex), "%%%02X", c);
			path += hex;
		}
	}
	char date[32];
	struct tm local;
	localtime_r(&when, &local);
	strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &local);
	return "[Trash Info]\nPath=" + path + "\nDeletionDate=" + date + "\n";
}


double
ParseTime(const std::string& input)
{
	std::string text = Trim(input);
	if (text.empty())
		return -1;
	double total = 0;
	size_t start = 0;
	int parts = 0;
	while (start <= text.size()) {
		size_t colon = text.find(':', start);
		std::string part = text.substr(start,
			colon == std::string::npos ? std::string::npos : colon - start);
		if (part.empty() || ++parts > 3)
			return -1;
		char* end = NULL;
		double value = strtod(part.c_str(), &end);
		if (*end != '\0' || value < 0 || !isdigit((unsigned char)part[0]))
			return -1;
		total = total * 60 + value;
		if (colon == std::string::npos)
			break;
		start = colon + 1;
	}
	return total;
}
