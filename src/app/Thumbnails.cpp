// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Thumbnails.h"

#include "Settings.h"

#include <Directory.h>
#include <Entry.h>
#include <TranslationUtils.h>
#include <View.h>

#include <algorithm>
#include <ctime>
#include <cstdio>

static const size_t kMaxFetches = 4;
static const time_t kKeepFor = 30 * 24 * 3600;   // on disk


ThumbnailCache::ThumbnailCache()
	:
	fDir(CacheDir())
{
	_Prune();
}


// pictures nobody has needed for a month go
void
ThumbnailCache::_Prune()
{
	BDirectory dir(fDir);
	BEntry entry;
	time_t old = time(NULL) - kKeepFor;
	while (dir.GetNextEntry(&entry) == B_OK) {
		time_t modified;
		if (entry.GetModificationTime(&modified) == B_OK && modified < old)
			entry.Remove();
	}
}


void
ThumbnailCache::Forget()
{
	for (auto& [url, bitmap] : fBitmaps)
		delete bitmap;
	fBitmaps.clear();
}


ThumbnailCache::~ThumbnailCache()
{
	for (auto& [url, job] : fRunning)
		job->Stop();
	fRunning.clear();
	for (auto& [url, bitmap] : fBitmaps)
		delete bitmap;
}


BString
ThumbnailCache::_PathFor(const std::string& url) const
{
	// FNV-1a of the address as the file name
	unsigned long long hash = 1469598103934665603ULL;
	for (unsigned char c : url) {
		hash ^= c;
		hash *= 1099511628211ULL;
	}
	char name[32];
	snprintf(name, sizeof(name), "/%016llx", hash);
	BString path = fDir;
	path << name;
	return path;
}


// Scaled to fill kWidth x kHeight, cropped in the middle, as the lists draw them
BBitmap*
ThumbnailCache::_Load(const BString& path)
{
	BBitmap* source = BTranslationUtils::GetBitmapFile(path.String());
	if (source == NULL)
		return NULL;
	BRect bounds(0, 0, kWidth - 1, kHeight - 1);
	BBitmap* scaled = new BBitmap(bounds, B_BITMAP_ACCEPTS_VIEWS, B_RGB32);
	BView* view = new BView(bounds, "scale", 0, 0);
	scaled->AddChild(view);
	scaled->Lock();
	BRect from = source->Bounds();
	float scale = std::max(kWidth / from.Width(), kHeight / from.Height());
	float w = kWidth / scale, h = kHeight / scale;
	BRect crop(from.left + (from.Width() - w) / 2, from.top + (from.Height() - h) / 2, 0, 0);
	crop.right = crop.left + w;
	crop.bottom = crop.top + h;
	view->DrawBitmap(source, crop, bounds, B_FILTER_BITMAP_BILINEAR);
	view->Sync();
	scaled->Unlock();
	scaled->RemoveChild(view);
	delete view;
	delete source;
	return scaled;
}


const BBitmap*
ThumbnailCache::Get(const std::string& url)
{
	if (url.empty())
		return NULL;
	auto found = fBitmaps.find(url);
	if (found != fBitmaps.end())
		return found->second;
	if (fRunning.count(url) > 0
		|| std::find(fWaiting.begin(), fWaiting.end(), url) != fWaiting.end())
		return NULL;
	BString path = _PathFor(url);
	BEntry entry(path);
	if (entry.Exists()) {
		entry.SetModificationTime(time(NULL));   // still in use: keep it
		BBitmap* bitmap = _Load(path);
		fBitmaps[url] = bitmap;
		return bitmap;
	}
	fWaiting.push_back(url);
	_StartNext();
	return NULL;
}


void
ThumbnailCache::_StartNext()
{
	while (fRunning.size() < kMaxFetches && !fWaiting.empty()) {
		std::string url = fWaiting.front();
		fWaiting.pop_front();
		BString path = _PathFor(url);
		BString part = path;
		part << ".part";
		auto job = std::make_unique<Job>();
		// curl is part of Haiku; write to .part and rename, so a broken
		// download is never taken for a picture
		job->Start({"sh", "-c", "curl -sfL --max-time 30 -o \"$1\" \"$2\" && mv \"$1\" \"$3\"",
			"thumb", part.String(), url, path.String()});
		fRunning[url] = std::move(job);
	}
}


bool
ThumbnailCache::Poll()
{
	bool arrived = false;
	for (auto it = fRunning.begin(); it != fRunning.end();) {
		int status;
		if (!it->second->Done(&status)) {
			++it;
			continue;
		}
		BBitmap* bitmap = status == 0 ? _Load(_PathFor(it->first)) : NULL;
		fBitmaps[it->first] = bitmap;
		arrived |= bitmap != NULL;
		it = fRunning.erase(it);
	}
	_StartNext();
	return arrived;
}
