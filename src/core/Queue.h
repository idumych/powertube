// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// The downloads: waiting, running, finished, failed. Their progress comes from
// yt-dlp's output lines; the list is kept in a JSON file. No Haiku headers.
#pragma once

#include "Json.h"
#include "Options.h"

#include <ctime>
#include <string>
#include <vector>

enum DownloadState {
	kStateQueued = 0,      // waits for a free slot
	kStateScheduled,       // waits for its start time
	kStateRunning,
	kStateDone,
	kStateCancelled,
	kStateFailed
};

const char* StateName(DownloadState state);   // "Queued", "Running"...

struct Download {
	int id = 0;
	std::string url;
	std::string title;
	std::string uploader;
	std::string thumbnail;
	double duration = 0;
	DownloadOptions options;
	DownloadState state = kStateQueued;
	time_t added = 0;
	time_t startAt = 0;            // kStateScheduled: when to start
	time_t finished = 0;
	std::vector<std::string> files;   // what it produced
	std::vector<std::string> targets; // files yt-dlp started writing, for cleaning up
	std::string error;             // the last ERROR: line
	std::string log;               // yt-dlp's output, capped
	int pid = 0;                   // kStateRunning: yt-dlp's process (and group), so a
	                               // yt-dlp left behind by a crash can be stopped

	// live, not saved
	double percent = -1;           // 0..100, -1 = unknown
	double speed = 0;              // bytes/s
	double eta = -1;               // seconds
	long long downloaded = 0;
	long long total = 0;
	std::string phase;             // "Downloading", "Merging", "Converting"...

	bool Active() const { return state == kStateQueued || state == kStateScheduled
		|| state == kStateRunning; }
	Json ToJson() const;
	static Download FromJson(const Json& json);
};

// What one output line of a download says
struct OutputLine {
	enum Kind { kOther, kProgress, kDone, kError, kPhase, kTarget } kind = kOther;
	double percent = -1;
	double speed = 0;
	double eta = -1;
	long long downloaded = 0;
	long long total = 0;
	std::string text;              // kDone, kTarget: a path; kError: the message;
	                               // kPhase: its name
};

OutputLine ParseOutputLine(const std::string& line);
// Apply a line to the download (progress, files, error, log)
void ApplyOutputLine(Download& download, const std::string& line);
// yt-dlp has ended: cancelled if it was stopped, finished if it exited with 0,
// failed otherwise (with a message if yt-dlp gave none). A finished one keeps only
// the end of its log, so the saved list doesn't grow with every download's output.
void FinishDownload(Download& download, int status, bool stopped, time_t now);

// What an unfinished download leaves behind: its .part and .ytdl files, and
// pieces it had finished but not yet merged (not the finished files themselves)
std::vector<std::string> LeftoverFiles(const Download& download);

class DownloadList {
public:
	Download& Add(const Download& download);    // gets an id and a time
	Download* Find(int id);
	bool Remove(int id);
	std::vector<Download>& Items() { return fItems; }
	const std::vector<Download>& Items() const { return fItems; }

	// Which waiting downloads to start now, oldest first, so that no more than
	// maxRunning run at once; scheduled ones whose time has come count as waiting
	std::vector<int> ToStart(int maxRunning, time_t now) const;
	int RunningCount() const;
	// After a restart nothing of ours runs: running ones go back to the queue.
	// Returns the yt-dlp processes they had, which may still be running if the
	// app didn't quit normally.
	std::vector<int> Recover();
	// Forget finished ones (keepHistory false = incognito)
	void ClearFinished();

	std::string Save() const;
	bool Load(const std::string& text);

private:
	std::vector<Download> fItems;
	int fNextId = 1;
};

// Formatting for the lists
std::string SpeedString(double bytesPerSecond);   // "1.2 MB/s"
std::string EtaString(double seconds);            // "3:05 left"
