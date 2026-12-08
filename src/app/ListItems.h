// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// The rows of the three lists: a found video, and a download (in the queue or the
// history), each with its picture.
#pragma once

#include "Media.h"
#include "Queue.h"

#include <ListItem.h>

class ThumbnailCache;

class ResultItem : public BListItem {
public:
	ResultItem(const MediaInfo& info, ThumbnailCache* thumbnails);
	void DrawItem(BView* owner, BRect frame, bool complete) override;
	void Update(BView* owner, const BFont* font) override;
	const MediaInfo& Info() const { return fInfo; }
	void SetInfo(const MediaInfo& info) { fInfo = info; }

private:
	MediaInfo fInfo;
	ThumbnailCache* fThumbnails;
};

class DownloadItem : public BListItem {
public:
	// download: looked up on each draw, as the list changes under it
	DownloadItem(int id, const std::vector<Download>* downloads, ThumbnailCache* thumbnails);
	void DrawItem(BView* owner, BRect frame, bool complete) override;
	void Update(BView* owner, const BFont* font) override;
	int Id() const { return fId; }

private:
	const Download* _Download() const;

	int fId;
	const std::vector<Download>* fDownloads;
	ThumbnailCache* fThumbnails;
};

// The line under a download's title: what it does now, or what it gave
std::string DownloadStatusLine(const Download& download);
