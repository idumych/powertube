// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Downloads.h"

#include "Settings.h"

#include <Directory.h>
#ifdef __HAIKU__
#include <OS.h>
#endif

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fstream>

#include <ctime>
#include <unistd.h>


static BString
ListPath()
{
	BString path = SettingsDir();
	path << "/downloads.json";
	return path;
}


// Is the process with this pid one of our yt-dlps? false if it's gone
static bool
IsYtDlp(int pid)
{
#ifdef __HAIKU__
	team_info info;
	if (get_team_info(pid, &info) != B_OK)
		return false;
	return strstr(info.args, "yt-dlp") != NULL;   // "python3.14 .../yt-dlp ..."
#else
	std::ifstream in("/proc/" + std::to_string(pid) + "/cmdline");
	std::string cmdline((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	return cmdline.find("yt-dlp") != std::string::npos;
#endif
}


static bool
GroupAlive(int pid)
{
	return kill(-pid, 0) == 0 || errno == EPERM;
}


// A yt-dlp (and its ffmpeg) left running when the app was killed or crashed would
// write the same files as the run that is about to start: stop it first. Its group
// is ours if the leader is still yt-dlp, or gone while the group lives on (a group
// id isn't given to a new process while the group exists).
static void
StopLeftover(int pid)
{
	if (!GroupAlive(pid))
		return;
	bool leaderAlive = kill(pid, 0) == 0;
	if (leaderAlive && !IsYtDlp(pid))
		return;   // the pid belongs to something else by now
	kill(-pid, SIGTERM);
	for (int i = 0; i < 50 && GroupAlive(pid); i++)
		usleep(100000);
	if (GroupAlive(pid))
		kill(-pid, SIGKILL);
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
	for (int pid : fList.Recover())
		StopLeftover(pid);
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
	if (job->Start(args, d.options.outputDir))
		d.pid = job->Pid();
	fJobs[d.id] = std::move(job);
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
				FinishDownload(*d, status, job.Stopped(), time(NULL));
				fDirty = true;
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
