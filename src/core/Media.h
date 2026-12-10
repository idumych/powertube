// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// What yt-dlp tells us about a link (its -J output): one video with its formats, or a
// playlist, channel or search with its entries. No Haiku headers.
#pragma once

#include "Json.h"

#include <string>
#include <vector>

struct MediaFormat {
	std::string id;            // format_id, for -f
	std::string ext;           // container: webm, mp4, m4a...
	std::string vcodec;        // "" for audio only
	std::string acodec;        // "" for video only
	std::string note;          // format_note: "1080p", "medium"...
	int height = 0;
	double fps = 0;
	double bitrate = 0;        // kbit/s (abr for audio, tbr otherwise)
	long long size = 0;        // bytes, exact or approximate; 0 = unknown
	bool stream = false;       // HLS or DASH pieces rather than one file

	bool HasVideo() const { return !vcodec.empty(); }
	bool HasAudio() const { return !acodec.empty(); }
	// "1080p  VP9  4.9 MB", "Opus 129 kbit/s  3.0 MB"
	std::string Label() const;
};

struct MediaInfo {
	std::string id;
	std::string url;           // the page to download from
	std::string title;
	std::string uploader;
	std::string thumbnail;     // a small picture's address, "" if none
	std::string extractor;     // "Youtube", "Vimeo"...
	double duration = 0;       // seconds, 0 = unknown or live
	std::string uploadDate;    // YYYYMMDD
	std::vector<MediaFormat> formats;   // empty for flat playlist entries
	bool isLive = false;
};

// A video gives one entry; a playlist, channel or search gives its entries and
// sets listTitle. False if the JSON doesn't look like yt-dlp's.
bool ParseMediaJson(const Json& json, std::vector<MediaInfo>& entries,
	std::string& listTitle);

// The output of InfoArgs' yt-dlp run (stdout and stderr mixed): -J prints its answer
// on one line. False with error set (yt-dlp's last ERROR: line, or "") if there's
// no usable answer.
bool ParseLookupOutput(const std::string& output, std::vector<MediaInfo>& entries,
	std::string& listTitle, std::string& error);

// Formats with video, best first, and formats with only audio, best first
std::vector<MediaFormat> VideoFormats(const std::vector<MediaFormat>& formats);
std::vector<MediaFormat> AudioFormats(const std::vector<MediaFormat>& formats);

// What a download is expected to fetch: the formats yt-dlp's selection picks (with its
// default preferences: resolution, frame rate, codec AV1 > VP9 > HEVC > AVC, then size;
// audio Opus > AAC, never the "-drc" tracks unless there's nothing else), and their size.
struct FormatChoice {
	const MediaFormat* video = nullptr;   // nullptr for audio downloads
	const MediaFormat* audio = nullptr;   // nullptr when the video format has sound
	long long size = 0;                   // bytes; 0 = can't tell
	bool exact = false;                   // all sizes given, nothing estimated
	std::string Label() const;            // "1080p VP9 + Opus", "Opus 130 kbit/s"
};

struct DownloadOptions;
// For a single video with known formats; options as the download window has them
// (type, formatId, maxHeight, worst, audioFormat, cutStart/cutEnd).
FormatChoice ChooseFormats(const std::vector<MediaFormat>& formats,
	const DownloadOptions& options, double duration);
// A format as the download window's list shows it: a picture-only format as what the
// download gives (the best sound is added), with the size of both: "858p  AV1  mp4
// 122.8 MB" instead of "858p  AV1  no sound  mp4  112.8 MB"
std::string FormatMenuLabel(const MediaFormat& format, const std::vector<MediaFormat>& formats,
	double duration);
// The size of one format: given, or its bitrate times the length; 0 = unknown
long long FormatSize(const MediaFormat& format, double duration, bool* exact = nullptr);

std::string DurationString(double seconds);   // "3:13", "1:02:03", "" for 0
std::string SizeString(long long bytes);      // "4.9 MB", "813 kB", "" for 0
std::string CodecName(const std::string& codec);   // "avc1.640028" -> "AVC", "opus" -> "Opus"
std::string DateString(const std::string& yyyymmdd);   // "2023-04-21"
