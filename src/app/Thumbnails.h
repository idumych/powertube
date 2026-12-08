// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// Small pictures for the lists: fetched with curl into
// B_USER_CACHE_DIRECTORY/PowerTube/thumbnails, read through the Translation Kit and
// scaled to one size. Used from the main window's thread only.
#pragma once

#include "Process.h"

#include <Bitmap.h>
#include <String.h>

#include <deque>
#include <map>
#include <memory>
#include <string>

class ThumbnailCache {
public:
	static const int kWidth = 128;
	static const int kHeight = 72;

	ThumbnailCache();
	~ThumbnailCache();

	// The picture if it's here; otherwise starts fetching it and returns NULL
	const BBitmap* Get(const std::string& url);
	// Follow the fetches; true if a picture arrived
	bool Poll();
	// Let go of the pictures in memory (they're read from disk again when drawn)
	void Forget();

private:
	BBitmap* _Load(const BString& path);
	void _Prune();
	BString _PathFor(const std::string& url) const;
	void _StartNext();

	BString fDir;
	std::map<std::string, BBitmap*> fBitmaps;      // NULL = failed, don't retry
	std::map<std::string, std::unique_ptr<Job>> fRunning;
	std::deque<std::string> fWaiting;
};
