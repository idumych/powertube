// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Runs the download list: starts yt-dlp for waiting downloads, follows their output,
// and keeps the list in B_USER_SETTINGS_DIRECTORY/PowerTube/downloads.json. Lives in
// the main window's thread, which calls Poll() from a timer.
#pragma once

#include "Process.h"
#include "Queue.h"

#include <map>
#include <memory>

struct AppSettings;

class DownloadManager {
public:
	DownloadManager(const AppSettings& settings);
	~DownloadManager();            // stops what runs; it continues next time

	void Load();
	void Save();

	int Add(const Download& download);
	// Follow the running ones and start waiting ones. True if anything changed.
	bool Poll();

	void Cancel(int id);
	void Retry(int id);            // a failed or cancelled one goes back in the queue
	void StartNow(int id);         // a scheduled one, without waiting for its time
	void Remove(int id);           // cancels it first
	void ClearHistory();

	Download* Find(int id) { return fList.Find(id); }
	const std::vector<Download>& Items() const { return fList.Items(); }
	int ActiveCount() const;

private:
	void _Start(Download& download);
	void _Finish(Download& download, int status, bool stopped);

	const AppSettings& fSettings;
	DownloadList fList;
	std::map<int, std::unique_ptr<Job>> fJobs;
	bool fDirty = false;
};
