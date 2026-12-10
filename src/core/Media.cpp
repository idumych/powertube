// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Media.h"

#include "Options.h"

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


// Only web addresses: anything else would reach curl as an option ("-O", "-K...")
static bool
IsWebAddress(const std::string& url)
{
	return url.compare(0, 7, "http://") == 0 || url.compare(0, 8, "https://") == 0;
}


static std::string
PickThumbnail(const Json& json, const std::string& extractor, const std::string& id)
{
	// YouTube's small 320x180 picture (the listed ones are 720p WebP)
	if (!id.empty() && (extractor == "Youtube" || extractor == "youtube"))
		return "https://i.ytimg.com/vi/" + id + "/mqdefault.jpg";
	std::string thumbnail = json.Str("thumbnail");
	if (IsWebAddress(thumbnail))
		return thumbnail;
	const Json& thumbnails = json["thumbnails"];
	// the list goes from small to large; take the first JPEG or PNG one
	for (const Json& t : thumbnails.Items()) {
		std::string url = t.Str("url");
		if (IsWebAddress(url) && (url.find(".jpg") != std::string::npos
				|| url.find(".png") != std::string::npos))
			return url;
	}
	std::string last = thumbnails.Size() > 0 ? thumbnails[thumbnails.Size() - 1].Str("url") : "";
	return IsWebAddress(last) ? last : "";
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


bool
ParseLookupOutput(const std::string& output, std::vector<MediaInfo>& entries,
	std::string& listTitle, std::string& error)
{
	std::string jsonLine;
	error.clear();
	size_t start = 0;
	while (start < output.size()) {
		size_t end = output.find('\n', start);
		std::string line = output.substr(start, end == std::string::npos ? end : end - start);
		if (!line.empty() && line[0] == '{')
			jsonLine = line;
		else if (line.compare(0, 7, "ERROR: ") == 0)
			error = line.substr(7);
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	Json json;
	return !jsonLine.empty() && Json::Parse(jsonLine, json)
		&& ParseMediaJson(json, entries, listTitle);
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


static int
VideoCodecRank(const std::string& codec)
{
	std::string name = CodecName(codec);
	if (name == "AV1") return 4;
	if (name == "VP9") return 3;
	if (name == "HEVC") return 2;
	if (name == "AVC") return 1;
	return 0;
}


static int
AudioCodecRank(const std::string& codec)
{
	std::string name = CodecName(codec);
	if (name == "FLAC") return 5;
	if (name == "Opus") return 4;
	if (name == "Vorbis") return 3;
	if (name == "AAC") return 2;
	if (name == "MP3") return 1;
	return 0;
}


static bool
IsDrc(const MediaFormat& f)
{
	return f.id.find("-drc") != std::string::npos;
}


long long
FormatSize(const MediaFormat& f, double duration, bool* exact)
{
	if (f.size > 0) {
		if (exact != nullptr)
			*exact = true;
		return f.size;
	}
	if (exact != nullptr)
		*exact = false;
	// kbit/s for the whole length
	return f.bitrate > 0 && duration > 0 ? (long long)(f.bitrate * 125 * duration) : 0;
}


// true if a is better than b, as yt-dlp's default format sort would have it
static bool
BetterVideo(const MediaFormat& a, const MediaFormat& b, double duration)
{
	if (a.height != b.height)
		return a.height > b.height;
	if ((int)(a.fps + 0.5) != (int)(b.fps + 0.5))
		return a.fps > b.fps;
	if (VideoCodecRank(a.vcodec) != VideoCodecRank(b.vcodec))
		return VideoCodecRank(a.vcodec) > VideoCodecRank(b.vcodec);
	long long sa = FormatSize(a, duration), sb = FormatSize(b, duration);
	if (sa != sb)
		return sa > sb;
	return !a.stream && b.stream;
}


static bool
BetterAudio(const MediaFormat& a, const MediaFormat& b, double duration)
{
	if (IsDrc(a) != IsDrc(b))
		return !IsDrc(a);
	if (AudioCodecRank(a.acodec) != AudioCodecRank(b.acodec))
		return AudioCodecRank(a.acodec) > AudioCodecRank(b.acodec);
	if (a.bitrate != b.bitrate)
		return a.bitrate > b.bitrate;
	return !a.stream && b.stream;
}


// The best (or worst) of the formats that pass the filter
template<typename Filter, typename Better>
static const MediaFormat*
Pick(const std::vector<MediaFormat>& formats, Filter filter, Better better, bool worst)
{
	const MediaFormat* chosen = nullptr;
	for (const MediaFormat& f : formats) {
		if (!filter(f))
			continue;
		if (chosen == nullptr || (worst ? better(*chosen, f) : better(f, *chosen)))
			chosen = &f;
	}
	return chosen;
}


// What an audio format conversion leaves, in kbit/s; 0 = the size stays as it is
static double
ConvertedBitrate(const std::string& audioFormat, const MediaFormat& source)
{
	if (audioFormat.empty())
		return 0;
	std::string sourceName = CodecName(source.acodec);
	if ((audioFormat == "opus" && sourceName == "Opus")
		|| (audioFormat == "m4a" && sourceName == "AAC"))
		return 0;   // repackaged, not converted
	if (audioFormat == "mp3")
		return 245;   // LAME VBR at --audio-quality 0
	if (audioFormat == "m4a")
		return 256;
	if (audioFormat == "opus")
		return 160;
	if (audioFormat == "flac")
		return 900;
	if (audioFormat == "wav")
		return 1536;   // 48 kHz, 16 bit, stereo
	return 0;
}


FormatChoice
ChooseFormats(const std::vector<MediaFormat>& formats, const DownloadOptions& o,
	double duration)
{
	FormatChoice choice;
	auto betterVideo = [duration](const MediaFormat& a, const MediaFormat& b) {
		return BetterVideo(a, b, duration);
	};
	auto betterAudio = [duration](const MediaFormat& a, const MediaFormat& b) {
		return BetterAudio(a, b, duration);
	};
	auto audioOnly = [](const MediaFormat& f) { return f.HasAudio() && !f.HasVideo(); };
	auto anyVideo = [](const MediaFormat& f) { return f.HasVideo(); };

	if (o.type == kTypeCommand)
		return choice;
	if (!o.formatId.empty()) {
		for (const MediaFormat& f : formats)
			if (f.id == o.formatId)
				(f.HasVideo() ? choice.video : choice.audio) = &f;
		// a picture-only format gets the best sound ("ID+ba")
		if (choice.video != nullptr && !choice.video->HasAudio())
			choice.audio = Pick(formats, audioOnly, betterAudio, false);
	} else if (o.type == kTypeAudio) {
		choice.audio = Pick(formats, audioOnly, betterAudio, o.worst);
		if (choice.audio == nullptr)   // "ba/b": a format with sound, if none has only sound
			choice.video = Pick(formats, [](const MediaFormat& f) { return f.HasAudio(); },
				betterVideo, o.worst);
	} else {
		int cap = o.worst ? 0 : o.maxHeight;
		auto fits = [cap](const MediaFormat& f) {
			return f.HasVideo() && (cap == 0 || (f.height > 0 && f.height <= cap));
		};
		choice.video = Pick(formats, fits, betterVideo, o.worst);
		if (choice.video == nullptr)
			choice.video = Pick(formats, anyVideo, betterVideo, o.worst);
		if (choice.video != nullptr && !choice.video->HasAudio())
			choice.audio = Pick(formats, audioOnly, betterAudio, o.worst);
	}
	if (choice.video == nullptr && choice.audio == nullptr)
		return choice;

	bool exact = true, part;
	long long total = 0;
	if (choice.video != nullptr) {
		long long s = FormatSize(*choice.video, duration, &part);
		exact &= part;
		total += s;
		if (s == 0)
			return choice;   // can't tell
	}
	if (choice.audio != nullptr) {
		long long s = FormatSize(*choice.audio, duration, &part);
		exact &= part;
		if (o.type == kTypeAudio) {
			double kbps = ConvertedBitrate(o.audioFormat, *choice.audio);
			if (kbps > 0 && duration > 0) {
				s = (long long)(kbps * 125 * duration);
				exact = false;
			}
		}
		total += s;
		if (s == 0)
			return choice;
	}
	// only a part of it
	double from = o.cutStart.empty() ? 0 : ParseTime(o.cutStart);
	double to = o.cutEnd.empty() ? duration : ParseTime(o.cutEnd);
	if (duration > 0 && from >= 0 && to > from && (from > 0 || to < duration)) {
		total = (long long)(total * (std::min(to, duration) - from) / duration);
		exact = false;
	}
	choice.size = total;
	choice.exact = exact;
	return choice;
}


std::string
FormatMenuLabel(const MediaFormat& f, const std::vector<MediaFormat>& formats, double duration)
{
	if (!f.HasVideo() || f.HasAudio())
		return f.Label();
	MediaFormat shown = f;
	shown.acodec = "+";   // not "no sound": the sound comes with the download
	DownloadOptions o;
	o.formatId = f.id;
	FormatChoice choice = ChooseFormats(formats, o, duration);
	shown.size = 0;
	std::string label = shown.Label();
	// MediaFormat::Label() leaves out the codec of a format with sound; drop the size it
	// didn't print, and add the size of picture and sound together
	if (choice.size > 0)
		label += std::string("  ") + (choice.exact ? "" : "about ") + SizeString(choice.size);
	return label;
}


std::string
FormatChoice::Label() const
{
	std::string label;
	if (video != nullptr) {
		label = video->height > 0 ? std::to_string(video->height) + "p" : video->note;
		if (video->fps > 30)
			label += std::to_string((int)(video->fps + 0.5));
		label += " " + CodecName(video->vcodec);
	}
	if (audio != nullptr) {
		if (!label.empty())
			label += " + ";
		label += CodecName(audio->acodec);
		if (video == nullptr && audio->bitrate > 0)
			label += " " + std::to_string((int)(audio->bitrate + 0.5)) + " kbit/s";
	}
	return label;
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
