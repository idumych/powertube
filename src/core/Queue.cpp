// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "Queue.h"

#include "Media.h"

#include <algorithm>
#include <cstring>


static const size_t kMaxLog = 64 * 1024;          // while it runs, or when it failed
static const size_t kFinishedLog = 4 * 1024;      // once it has finished


static void
KeepLogEnd(std::string& log, size_t limit)
{
	if (log.size() <= limit)
		return;
	size_t cut = log.find('\n', log.size() - limit);
	log.erase(0, cut == std::string::npos ? log.size() - limit : cut + 1);
}


const char*
StateName(DownloadState state)
{
	switch (state) {
		case kStateQueued: return "Queued";
		case kStateScheduled: return "Scheduled";
		case kStateRunning: return "Running";
		case kStateDone: return "Finished";
		case kStateCancelled: return "Cancelled";
		case kStateFailed: return "Failed";
	}
	return "";
}


Json
Download::ToJson() const
{
	Json j = Json::Object();
	j.Set("id", id);
	j.Set("url", url);
	j.Set("title", title);
	j.Set("uploader", uploader);
	j.Set("thumbnail", thumbnail);
	j.Set("duration", duration);
	j.Set("options", options.ToJson());
	j.Set("state", (int)state);
	j.Set("added", (long long)added);
	j.Set("startAt", (long long)startAt);
	j.Set("finished", (long long)finished);
	Json fileList = Json::Array();
	for (const std::string& f : files)
		fileList.Push(f);
	j.Set("files", fileList);
	Json targetList = Json::Array();
	for (const std::string& t : targets)
		targetList.Push(t);
	j.Set("targets", targetList);
	j.Set("error", error);
	j.Set("log", log);
	j.Set("pid", pid);
	return j;
}


Download
Download::FromJson(const Json& j)
{
	Download d;
	d.id = (int)j.Num("id");
	d.url = j.Str("url");
	d.title = j.Str("title");
	d.uploader = j.Str("uploader");
	d.thumbnail = j.Str("thumbnail");
	d.duration = j.Num("duration");
	d.options = DownloadOptions::FromJson(j["options"]);
	int state = (int)j.Num("state");
	d.state = state >= kStateQueued && state <= kStateFailed ? (DownloadState)state
		: kStateQueued;
	d.added = (time_t)j.Num("added");
	d.startAt = (time_t)j.Num("startAt");
	d.finished = (time_t)j.Num("finished");
	for (const Json& f : j["files"].Items())
		if (f.IsString())
			d.files.push_back(f.AsString());
	for (const Json& t : j["targets"].Items())
		if (t.IsString())
			d.targets.push_back(t.AsString());
	d.error = j.Str("error");
	d.log = j.Str("log");
	d.pid = (int)j.Num("pid");
	return d;
}


static bool
StartsWith(const std::string& s, const char* prefix)
{
	return s.compare(0, strlen(prefix), prefix) == 0;
}


OutputLine
ParseOutputLine(const std::string& rawLine)
{
	OutputLine out;
	std::string line = rawLine;
	while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
		line.pop_back();

	if (StartsWith(line, kProgressPrefix)) {
		Json json;
		if (!Json::Parse(line.substr(strlen(kProgressPrefix)), json) || !json.IsObject())
			return out;
		out.kind = OutputLine::kProgress;
		out.downloaded = (long long)json.Num("downloaded_bytes");
		out.total = (long long)json.Num("total_bytes", json.Num("total_bytes_estimate"));
		out.speed = json.Num("speed");
		out.eta = json.Num("eta", -1);
		if (out.total > 0)
			out.percent = 100.0 * out.downloaded / out.total;
		else if (json.Has("fragment_index") && json.Num("fragment_count") > 0)
			out.percent = 100.0 * json.Num("fragment_index") / json.Num("fragment_count");
		if (json.Str("status") == "finished")
			out.percent = 100;
		return out;
	}
	if (StartsWith(line, kDonePrefix)) {
		out.kind = OutputLine::kDone;
		out.text = line.substr(strlen(kDonePrefix));
		return out;
	}
	// "[download] Destination: /path/name.f399.mp4"
	static const char* const kDestination = "[download] Destination: ";
	if (StartsWith(line, kDestination)) {
		out.kind = OutputLine::kTarget;
		out.text = line.substr(strlen(kDestination));
		return out;
	}
	if (StartsWith(line, "ERROR: ")) {
		out.kind = OutputLine::kError;
		out.text = line.substr(7);
		return out;
	}
	// the post-processing steps yt-dlp announces
	static const std::pair<const char*, const char*> phases[] = {
		{"[Merger]", "Merging"}, {"[ExtractAudio]", "Converting"},
		{"[VideoRemuxer]", "Remuxing"}, {"[VideoConvertor]", "Converting"},
		{"[EmbedSubtitle]", "Adding subtitles"}, {"[EmbedThumbnail]", "Adding cover"},
		{"[Metadata]", "Adding details"}, {"[SponsorBlock]", "Removing sponsors"},
		{"[ModifyChapters]", "Removing sponsors"}, {"[SplitChapters]", "Splitting"},
		{"[FixupM3u8]", "Fixing"}, {"[FixupM4a]", "Fixing"}, {"[info]", "Preparing"},
		{"[youtube]", "Preparing"}};
	for (const auto& [prefix, name] : phases) {
		if (StartsWith(line, prefix)) {
			out.kind = OutputLine::kPhase;
			out.text = name;
			return out;
		}
	}
	return out;
}


void
ApplyOutputLine(Download& d, const std::string& line)
{
	OutputLine out = ParseOutputLine(line);
	switch (out.kind) {
		case OutputLine::kProgress:
			d.percent = out.percent;
			d.speed = out.speed;
			d.eta = out.eta;
			d.downloaded = out.downloaded;
			d.total = out.total;
			d.phase = "Downloading";
			return;   // too many to log
		case OutputLine::kDone:
			if (std::find(d.files.begin(), d.files.end(), out.text) == d.files.end())
				d.files.push_back(out.text);
			break;
		case OutputLine::kError:
			d.error = out.text;
			break;
		case OutputLine::kTarget:
			if (std::find(d.targets.begin(), d.targets.end(), out.text) == d.targets.end())
				d.targets.push_back(out.text);
			d.phase = "Downloading";
			break;
		case OutputLine::kPhase:
			d.phase = out.text;
			if (out.text != "Preparing")
				d.speed = 0, d.eta = -1;
			break;
		case OutputLine::kOther:
			break;
	}
	d.log += line;
	if (d.log.empty() || d.log.back() != '\n')
		d.log += '\n';
	KeepLogEnd(d.log, kMaxLog);
}


Download&
DownloadList::Add(const Download& download)
{
	fItems.push_back(download);
	Download& d = fItems.back();
	d.id = fNextId++;
	if (d.added == 0)
		d.added = time(NULL);
	return d;
}


Download*
DownloadList::Find(int id)
{
	for (Download& d : fItems)
		if (d.id == id)
			return &d;
	return NULL;
}


bool
DownloadList::Remove(int id)
{
	for (auto it = fItems.begin(); it != fItems.end(); ++it) {
		if (it->id == id) {
			fItems.erase(it);
			return true;
		}
	}
	return false;
}


int
DownloadList::RunningCount() const
{
	int running = 0;
	for (const Download& d : fItems)
		if (d.state == kStateRunning)
			running++;
	return running;
}


std::vector<int>
DownloadList::ToStart(int maxRunning, time_t now) const
{
	std::vector<int> start;
	int free = std::max(1, maxRunning) - RunningCount();
	for (const Download& d : fItems) {
		if (free <= 0)
			break;
		if (d.state == kStateQueued || (d.state == kStateScheduled && d.startAt <= now)) {
			start.push_back(d.id);
			free--;
		}
	}
	return start;
}


std::vector<int>
DownloadList::Recover()
{
	std::vector<int> pids;
	for (Download& d : fItems) {
		if (d.state == kStateRunning) {
			d.state = kStateQueued;
			d.percent = -1;
		}
		if (d.pid > 0)
			pids.push_back(d.pid);
		d.pid = 0;
	}
	return pids;
}


void
DownloadList::ClearFinished()
{
	fItems.erase(std::remove_if(fItems.begin(), fItems.end(),
		[](const Download& d) { return !d.Active(); }), fItems.end());
}


std::string
DownloadList::Save() const
{
	Json root = Json::Object();
	root.Set("version", 1);
	root.Set("nextId", fNextId);
	Json items = Json::Array();
	for (const Download& d : fItems)
		items.Push(d.ToJson());
	root.Set("downloads", items);
	return root.Write();
}


bool
DownloadList::Load(const std::string& text)
{
	Json root;
	if (!Json::Parse(text, root) || !root.IsObject())
		return false;
	fItems.clear();
	fNextId = std::max(1, (int)root.Num("nextId", 1));
	for (const Json& j : root["downloads"].Items()) {
		Download d = Download::FromJson(j);
		if (d.id <= 0 || d.url.empty())
			continue;
		fNextId = std::max(fNextId, d.id + 1);
		fItems.push_back(d);
	}
	return true;
}


void
FinishDownload(Download& d, int status, bool stopped, time_t now)
{
	d.finished = now;
	d.pid = 0;
	d.speed = 0;
	d.eta = -1;
	d.phase.clear();
	if (stopped)
		d.state = kStateCancelled;
	else if (status == 0) {
		d.state = kStateDone;
		d.percent = 100;
		KeepLogEnd(d.log, kFinishedLog);
	} else {
		d.state = kStateFailed;
		if (d.error.empty()) {
			d.error = status == 127
				? "yt-dlp couldn't be started (is Python 3 installed?)"
				: "yt-dlp stopped with status " + std::to_string(status);
		}
	}
}


std::vector<std::string>
LeftoverFiles(const Download& d)
{
	std::vector<std::string> leftovers;
	for (const std::string& target : d.targets) {
		leftovers.push_back(target + ".part");
		leftovers.push_back(target + ".ytdl");
		// a finished piece (.f399.mp4) waiting to be merged; never a finished file
		if (std::find(d.files.begin(), d.files.end(), target) == d.files.end())
			leftovers.push_back(target);
	}
	return leftovers;
}


std::string
SpeedString(double bytesPerSecond)
{
	if (bytesPerSecond <= 0)
		return "";
	return SizeString((long long)bytesPerSecond) + "/s";
}


std::string
EtaString(double seconds)
{
	if (seconds < 0)
		return "";
	return DurationString(seconds < 1 ? 1 : seconds) + " left";
}
