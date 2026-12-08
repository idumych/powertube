// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Media.h"

#include <algorithm>
#include <cstdio>
#include <cstring>


static std::string
Codec(const Json& json, const char* key)
{
	std::string codec = json.Str(key);
	return codec == "none" ? "" : codec;
}


static MediaFormat
ParseFormat(const Json& json)
{
	MediaFormat f;
	f.id = json.Str("format_id");
	if (json["format_id"].IsNumber())
		f.id = std::to_string((long long)json.Num("format_id"));
	f.ext = json.Str("ext");
	f.vcodec = Codec(json, "vcodec");
	f.acodec = Codec(json, "acodec");
	// storyboards and other pictures are "mhtml" with no codecs at all
	f.note = json.Str("format_note");
	f.height = (int)json.Num("height");
	f.fps = json.Num("fps");
	f.bitrate = f.vcodec.empty() ? json.Num("abr", json.Num("tbr")) : json.Num("tbr");
	f.size = (long long)json.Num("filesize", json.Num("filesize_approx"));
	std::string protocol = json.Str("protocol");
	f.stream = protocol.find("m3u8") != std::string::npos
		|| protocol.find("dash") != std::string::npos;
	return f;
}


static std::string
PickThumbnail(const Json& json, const std::string& extractor, const std::string& id)
{
	// YouTube's small 320x180 picture (the listed ones are 720p WebP)
	if (!id.empty() && (extractor == "Youtube" || extractor == "youtube"))
		return "https://i.ytimg.com/vi/" + id + "/mqdefault.jpg";
	std::string thumbnail = json.Str("thumbnail");
	if (!thumbnail.empty())
		return thumbnail;
	const Json& thumbnails = json["thumbnails"];
	// the list goes from small to large; take the first JPEG or PNG one
	for (const Json& t : thumbnails.Items()) {
		std::string url = t.Str("url");
		if (url.find(".jpg") != std::string::npos || url.find(".png") != std::string::npos)
			return url;
	}
	return thumbnails.Size() > 0 ? thumbnails[thumbnails.Size() - 1].Str("url") : "";
}


static MediaInfo
ParseEntry(const Json& json)
{
	MediaInfo info;
	info.id = json.Str("id");
	info.extractor = json.Str("extractor_key", json.Str("ie_key"));
	info.url = json.Str("webpage_url", json.Str("original_url", json.Str("url")));
	// flat YouTube entries give a bare id as url
	if (info.url.find("://") == std::string::npos && !info.id.empty()
		&& info.extractor == "Youtube")
		info.url = "https://www.youtube.com/watch?v=" + info.id;
	info.title = json.Str("title", json.Str("fulltitle"));
	info.uploader = json.Str("uploader", json.Str("channel", json.Str("uploader_id")));
	info.duration = json.Num("duration");
	info.uploadDate = json.Str("upload_date");
	info.isLive = json.Bool("is_live") || json.Str("live_status") == "is_live";
	info.thumbnail = PickThumbnail(json, info.extractor, info.id);
	for (const Json& f : json["formats"].Items()) {
		MediaFormat format = ParseFormat(f);
		if (format.HasVideo() || format.HasAudio())
			info.formats.push_back(format);
	}
	for (const auto& [language, tracks] : json["subtitles"].Members()) {
		if (language != "live_chat")
			info.subtitles.push_back(language);
	}
	info.hasChapters = json["chapters"].Size() > 0;
	return info;
}


bool
ParseMediaJson(const Json& json, std::vector<MediaInfo>& entries, std::string& listTitle)
{
	if (!json.IsObject())
		return false;
	std::string type = json.Str("_type", "video");
	if (type == "playlist" || type == "multi_video") {
		listTitle = json.Str("title");
		for (const Json& entry : json["entries"].Items()) {
			if (!entry.IsObject())
				continue;
			// a channel's tabs come as nested playlists
			if (entry.Str("_type") == "playlist") {
				std::string nestedTitle;
				ParseMediaJson(entry, entries, nestedTitle);
				continue;
			}
			MediaInfo info = ParseEntry(entry);
			// a channel's entries don't repeat who uploaded them
			if (info.uploader.empty())
				info.uploader = json.Str("uploader", json.Str("channel"));
			if (!info.url.empty())
				entries.push_back(info);
		}
		return true;
	}
	if (!json.Has("id") && !json.Has("url") && !json.Has("webpage_url"))
		return false;
	entries.push_back(ParseEntry(json));
	return true;
}


// A stream (HLS/DASH pieces) that a plain file of the same kind already offers
static bool
Duplicate(const MediaFormat& f, const std::vector<MediaFormat>& formats)
{
	if (!f.stream)
		return false;
	for (const MediaFormat& other : formats) {
		if (!other.stream && other.height == f.height
			&& CodecName(other.vcodec) == CodecName(f.vcodec)
			&& CodecName(other.acodec) == CodecName(f.acodec) && other.ext == f.ext)
			return true;
	}
	return false;
}


std::vector<MediaFormat>
VideoFormats(const std::vector<MediaFormat>& formats)
{
	std::vector<MediaFormat> result;
	for (const MediaFormat& f : formats)
		if (f.HasVideo() && !Duplicate(f, formats))
			result.push_back(f);
	std::stable_sort(result.begin(), result.end(),
		[](const MediaFormat& a, const MediaFormat& b) {
			if (a.height != b.height)
				return a.height > b.height;
			if (a.fps != b.fps)
				return a.fps > b.fps;
			return a.bitrate > b.bitrate;
		});
	return result;
}


std::vector<MediaFormat>
AudioFormats(const std::vector<MediaFormat>& formats)
{
	std::vector<MediaFormat> result;
	for (const MediaFormat& f : formats)
		if (f.HasAudio() && !f.HasVideo() && !Duplicate(f, formats))
			result.push_back(f);
	std::stable_sort(result.begin(), result.end(),
		[](const MediaFormat& a, const MediaFormat& b) { return a.bitrate > b.bitrate; });
	return result;
}


std::string
DurationString(double seconds)
{
	if (seconds <= 0)
		return "";
	long total = (long)(seconds + 0.5);
	char buffer[32];
	if (total >= 3600)
		snprintf(buffer, sizeof(buffer), "%ld:%02ld:%02ld", total / 3600, total / 60 % 60,
			total % 60);
	else
		snprintf(buffer, sizeof(buffer), "%ld:%02ld", total / 60, total % 60);
	return buffer;
}


std::string
SizeString(long long bytes)
{
	if (bytes <= 0)
		return "";
	char buffer[32];
	if (bytes >= 1000LL * 1000 * 1000)
		snprintf(buffer, sizeof(buffer), "%.1f GB", bytes / 1e9);
	else if (bytes >= 1000 * 1000)
		snprintf(buffer, sizeof(buffer), "%.1f MB", bytes / 1e6);
	else if (bytes >= 1000)
		snprintf(buffer, sizeof(buffer), "%.0f kB", bytes / 1e3);
	else
		snprintf(buffer, sizeof(buffer), "%lld bytes", bytes);
	return buffer;
}


std::string
CodecName(const std::string& codec)
{
	static const std::pair<const char*, const char*> names[] = {
		{"avc", "AVC"}, {"h264", "AVC"}, {"hev", "HEVC"}, {"hvc", "HEVC"},
		{"h265", "HEVC"}, {"vp09", "VP9"}, {"vp9", "VP9"}, {"vp8", "VP8"},
		{"av01", "AV1"}, {"av1", "AV1"}, {"opus", "Opus"}, {"mp4a", "AAC"},
		{"aac", "AAC"}, {"mp3", "MP3"}, {"vorbis", "Vorbis"}, {"flac", "FLAC"},
		{"ac-3", "AC-3"}, {"ec-3", "E-AC-3"}};
	for (const auto& [prefix, name] : names)
		if (codec.compare(0, strlen(prefix), prefix) == 0)
			return name;
	return codec;
}


std::string
MediaFormat::Label() const
{
	std::string label;
	auto add = [&label](const std::string& part) {
		if (part.empty())
			return;
		if (!label.empty())
			label += "  ";
		label += part;
	};
	if (HasVideo()) {
		if (height > 0) {
			std::string resolution = std::to_string(height) + "p";
			if (fps > 30)
				resolution += std::to_string((int)(fps + 0.5));
			add(resolution);
		} else
			add(note);
		add(CodecName(vcodec));
		if (!HasAudio())
			add("no sound");
	} else {
		add(CodecName(acodec));
		if (bitrate > 0)
			add(std::to_string((int)(bitrate + 0.5)) + " kbit/s");
	}
	add(ext);
	add(SizeString(size));
	if (stream)
		add("(stream)");
	return label;
}


std::string
DateString(const std::string& d)
{
	if (d.size() != 8)
		return d;
	return d.substr(0, 4) + "-" + d.substr(4, 2) + "-" + d.substr(6, 2);
}
