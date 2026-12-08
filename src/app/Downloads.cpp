// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Downloads.h"

#include "Settings.h"

#include <Directory.h>

#include <ctime>
#include <unistd.h>


static BString
ListPath()
{
	BString path = SettingsDir();
	path << "/downloads.json";
	return path;
}


DownloadManager::DownloadManager(const AppSettings& settings)
	:
	fSettings(settings)
{
}


DownloadManager::~DownloadManager()
{
	for (auto& [id, job] : fJobs)
		job->Stop();
	fJobs.clear();   // joins the readers
	fList.Recover();
	Save();
}


void
DownloadManager::Load()
{
	std::string text;
	if (ReadTextFile(ListPath(), text))
		fList.Load(text);
	fList.Recover();
}


void
DownloadManager::Save()
{
	WriteTextFile(ListPath(), fList.Save());
	fDirty = false;
}


int
DownloadManager::Add(const Download& download)
{
	int id = fList.Add(download).id;
	fDirty = true;
	return id;
}


void
DownloadManager::_Start(Download& d)
{
	if (!d.options.outputDir.empty())
		create_directory(d.options.outputDir.c_str(), 0755);
	auto job = std::make_unique<Job>();
	d.state = kStateRunning;
	d.error.clear();
	d.percent = -1;
	d.phase = "Starting";
	std::vector<std::string> args = DownloadArgs(d.options, d.url, fSettings.Tool());
	d.log += "$ " + JoinArgs(args) + "\n";
	job->Start(args, d.options.outputDir);
	fJobs[d.id] = std::move(job);
	fDirty = true;
}


void
DownloadManager::_Finish(Download& d, int status, bool stopped)
{
	d.finished = time(NULL);
	d.speed = 0;
	d.eta = -1;
	if (stopped)
		d.state = kStateCancelled;
	else if (status == 0) {
		d.state = kStateDone;
		d.percent = 100;
	} else {
		d.state = kStateFailed;
		if (d.error.empty()) {
			d.error = status == 127
				? "yt-dlp isn't installed (pkgman install yt_dlp)"
				: "yt-dlp stopped with status " + std::to_string(status);
		}
	}
	d.phase.clear();
	fDirty = true;
}


bool
DownloadManager::Poll()
{
	bool changed = false;
	for (auto it = fJobs.begin(); it != fJobs.end();) {
		Download* d = fList.Find(it->first);
		Job& job = *it->second;
		std::vector<std::string> lines = job.TakeLines();
		if (d != NULL) {
			for (const std::string& line : lines)
				ApplyOutputLine(*d, line);
		}
		changed |= !lines.empty();
		int status;
		if (job.Done(&status)) {
			// the last lines may have come in after TakeLines()
			if (d != NULL) {
				for (const std::string& line : job.TakeLines())
					ApplyOutputLine(*d, line);
				_Finish(*d, status, job.Stopped());
			}
			it = fJobs.erase(it);
			changed = true;
		} else
			++it;
	}

	if (fSettings.incognito) {
		std::vector<int> finished;
		for (const Download& d : fList.Items())
			if (d.state == kStateDone)
				finished.push_back(d.id);
		for (int id : finished)
			fList.Remove(id);
	}

	for (int id : fList.ToStart(fSettings.maxRunning, time(NULL))) {
		if (Download* d = fList.Find(id))
			_Start(*d);
		changed = true;
	}

	if (fDirty && changed)
		Save();
	return changed;
}


void
DownloadManager::Cancel(int id)
{
	Download* d = fList.Find(id);
	if (d == NULL)
		return;
	auto job = fJobs.find(id);
	if (job != fJobs.end())
		job->second->Stop();   // Poll() marks it cancelled when it has ended
	else if (d->state == kStateQueued || d->state == kStateScheduled) {
		d->state = kStateCancelled;
		fDirty = true;
		Save();
	}
}


void
DownloadManager::Retry(int id)
{
	Download* d = fList.Find(id);
	if (d == NULL || d->Active())
		return;
	d->state = kStateQueued;
	d->error.clear();
	d->files.clear();
	d->percent = -1;
	d->added = time(NULL);
	Save();
}


void
DownloadManager::StartNow(int id)
{
	Download* d = fList.Find(id);
	if (d != NULL && d->state == kStateScheduled) {
		d->state = kStateQueued;
		d->startAt = 0;
		Save();
	}
}


void
DownloadManager::Remove(int id)
{
	auto job = fJobs.find(id);
	if (job != fJobs.end()) {
		job->second->Stop();
		fJobs.erase(job);   // waits for it to end
	}
	// an unfinished one takes its partial files with it
	Download* d = fList.Find(id);
	if (d != NULL && d->state != kStateDone) {
		for (const std::string& path : LeftoverFiles(*d))
			unlink(path.c_str());
	}
	fList.Remove(id);
	Save();
}


void
DownloadManager::ClearHistory()
{
	fList.ClearFinished();
	Save();
}


int
DownloadManager::ActiveCount() const
{
	int count = 0;
	for (const Download& d : fList.Items())
		if (d.Active())
			count++;
	return count;
}
