// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// Host-side tests of src/core: no Haiku API. Fixtures are real yt-dlp output
// (tests/fixtures), captured on Haiku R1/beta6 with yt-dlp 2026.12.06.
#include "Json.h"
#include "Media.h"
#include "Options.h"
#include "Process.h"
#include "Queue.h"
#include "Templates.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>

static int sFailures = 0;
static int sChecks = 0;

#define CHECK(cond) do { sChecks++; if (!(cond)) { sFailures++; \
	fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { sChecks++; auto _a = (a); auto _b = (b); if (!(_a == _b)) { \
	sFailures++; std::ostringstream _s; _s << _a << " != " << _b; \
	fprintf(stderr, "%s:%d: %s == %s failed: %s\n", __FILE__, __LINE__, #a, #b, \
		_s.str().c_str()); } } while (0)


static std::string
ReadFile(const std::string& path)
{
	std::ifstream in(path, std::ios::binary);
	std::stringstream s;
	s << in.rdbuf();
	return s.str();
}


static bool
Contains(const std::vector<std::string>& args, const std::string& value)
{
	return std::find(args.begin(), args.end(), value) != args.end();
}


static std::string
After(const std::vector<std::string>& args, const std::string& flag)
{
	auto it = std::find(args.begin(), args.end(), flag);
	return it != args.end() && it + 1 != args.end() ? *(it + 1) : "<none>";
}


static void
TestJson()
{
	Json j;
	CHECK(Json::Parse("{\"a\": [1, 2.5, true, null, \"x\\u00e9\\ud83d\\ude00\"], \"b\": {}}", j));
	CHECK_EQ(j["a"].Size(), (size_t)5);
	CHECK_EQ(j["a"][1].AsNumber(), 2.5);
	CHECK(j["a"][2].AsBool());
	CHECK(j["a"][3].IsNull());
	CHECK_EQ(j["a"][4].AsString(), std::string("x\xc3\xa9\xf0\x9f\x98\x80"));
	CHECK(j["b"].IsObject());
	CHECK(j["missing"]["deeper"].IsNull());
	CHECK_EQ(j.Str("missing", "fallback"), std::string("fallback"));

	CHECK(!Json::Parse("{\"a\": }", j));
	CHECK(!Json::Parse("[1, 2", j));
	CHECK(!Json::Parse("{} trailing", j));
	CHECK(Json::Parse("{\"n\": NaN}", j));   // Python's json writes it

	Json built = Json::Object();
	built.Set("text", "line\n\"quoted\"\t\x01").Set("n", 42).Set("f", 0.5);
	Json back;
	CHECK(Json::Parse(built.Write(), back));
	CHECK_EQ(back.Str("text"), std::string("line\n\"quoted\"\t\x01"));
	CHECK_EQ(back.Num("n"), 42.0);
	CHECK_EQ(back.Num("f"), 0.5);
	CHECK_EQ(Json(42).Write(), std::string("42"));
}


static void
TestVideoInfo()
{
	Json json;
	CHECK(Json::Parse(ReadFile("tests/fixtures/video.json"), json));
	std::vector<MediaInfo> entries;
	std::string listTitle;
	CHECK(ParseMediaJson(json, entries, listTitle));
	CHECK_EQ(entries.size(), (size_t)1);
	CHECK(listTitle.empty());
	const MediaInfo& v = entries[0];
	CHECK_EQ(v.title, std::string("Me at the zoo"));
	CHECK_EQ(v.uploader, std::string("jawed"));
	CHECK_EQ(v.duration, 19.0);
	CHECK_EQ(v.url, std::string("https://www.youtube.com/watch?v=jNQXAC9IVRw"));
	CHECK_EQ(v.thumbnail, std::string("https://i.ytimg.com/vi/jNQXAC9IVRw/mqdefault.jpg"));
	CHECK_EQ(DateString(v.uploadDate), std::string("2005-04-24"));
	// storyboards (pictures) are dropped, the rest kept
	CHECK(!v.formats.empty());
	for (const MediaFormat& f : v.formats)
		CHECK(f.HasVideo() || f.HasAudio());

	std::vector<MediaFormat> video = VideoFormats(v.formats);
	std::vector<MediaFormat> audio = AudioFormats(v.formats);
	CHECK(!video.empty());
	CHECK(!audio.empty());
	for (size_t i = 1; i < video.size(); i++)
		CHECK(video[i - 1].height >= video[i].height);
	for (size_t i = 1; i < audio.size(); i++)
		CHECK(audio[i - 1].bitrate >= audio[i].bitrate);
	for (const MediaFormat& f : audio)
		CHECK(!f.HasVideo());
	CHECK(!video[0].Label().empty());
	CHECK(audio[0].Label().find("kbit/s") != std::string::npos);
}


static void
TestChooseFormats()
{
	Json json;
	CHECK(Json::Parse(ReadFile("tests/fixtures/video.json"), json));
	std::vector<MediaInfo> entries;
	std::string listTitle;
	CHECK(ParseMediaJson(json, entries, listTitle));
	const MediaInfo& v = entries[0];

	// best: the highest video, AV1 before VP9 before AVC, and the best sound, Opus
	// before AAC, never a -drc track
	DownloadOptions best;
	FormatChoice c = ChooseFormats(v.formats, best, v.duration);
	CHECK(c.video != nullptr && c.audio != nullptr);
	int top = 0;
	for (const MediaFormat& f : v.formats)
		if (f.HasVideo())
			top = std::max(top, f.height);
	CHECK_EQ(c.video->height, top);
	CHECK_EQ(c.audio->id, std::string("251"));
	CHECK(c.size > c.audio->size);
	CHECK(c.Label().find(" + Opus") != std::string::npos);

	DownloadOptions capped;
	capped.maxHeight = 144;
	c = ChooseFormats(v.formats, capped, v.duration);
	CHECK_EQ(c.video->height, 144);
	CHECK_EQ(CodecName(c.video->vcodec), std::string("VP9"));   // 278: no AV1 at 144p here

	DownloadOptions smallest;
	smallest.worst = true;
	FormatChoice w = ChooseFormats(v.formats, smallest, v.duration);
	CHECK(w.size > 0 && w.size < ChooseFormats(v.formats, best, v.duration).size);

	// an exact picture-only format gets the best sound added, sizes as given
	DownloadOptions picked;
	picked.formatId = "242";
	c = ChooseFormats(v.formats, picked, v.duration);
	CHECK_EQ(c.video->id, std::string("242"));
	CHECK_EQ(c.audio->id, std::string("251"));
	CHECK_EQ(c.size, 293080LL + 252182LL);
	CHECK(c.exact);

	// audio: as it comes is the source's size; MP3 is estimated from its bitrate
	DownloadOptions audio;
	audio.type = kTypeAudio;
	c = ChooseFormats(v.formats, audio, v.duration);
	CHECK(c.video == nullptr);
	CHECK_EQ(c.size, 252182LL);
	audio.audioFormat = "mp3";
	c = ChooseFormats(v.formats, audio, v.duration);
	CHECK_EQ(c.size, (long long)(245 * 125 * v.duration));
	CHECK(!c.exact);

	// half of it, half the size
	DownloadOptions part = picked;
	part.cutStart = "0:00";
	part.cutEnd = DurationString(v.duration / 2);
	c = ChooseFormats(v.formats, part, v.duration);
	CHECK(c.size > 0 && c.size < 293080LL + 252182LL);

	// the list shows a picture-only format with the sound it gets, and both sizes
	for (const MediaFormat& f : v.formats) {
		if (f.id != "242")
			continue;
		std::string label = FormatMenuLabel(f, v.formats, v.duration);
		CHECK(label.find("no sound") == std::string::npos);
		CHECK(label.find("240p") == 0);
		CHECK(label.find(SizeString(293080LL + 252182LL)) != std::string::npos);
		CHECK(label.find(SizeString(293080LL)) == std::string::npos);
	}
	for (const MediaFormat& f : v.formats)
		if (f.id == "251")
			CHECK_EQ(FormatMenuLabel(f, v.formats, v.duration), f.Label());   // sound: as is

	// a stream with no size is estimated from its bitrate
	MediaFormat stream;
	stream.vcodec = "vp9";
	stream.bitrate = 800;
	stream.stream = true;
	bool exact = true;
	CHECK_EQ(FormatSize(stream, 10, &exact), 1000000LL);
	CHECK(!exact);
	stream.bitrate = 0;
	CHECK_EQ(FormatSize(stream, 10), 0LL);

	// nothing to choose from
	CHECK(ChooseFormats({}, best, 10).size == 0);
}


static void
TestSearch()
{
	Json json;
	CHECK(Json::Parse(ReadFile("tests/fixtures/search.json"), json));
	std::vector<MediaInfo> entries;
	std::string listTitle;
	CHECK(ParseMediaJson(json, entries, listTitle));
	CHECK_EQ(entries.size(), (size_t)3);
	CHECK_EQ(listTitle, std::string("haiku os"));
	for (const MediaInfo& e : entries) {
		CHECK(e.url.compare(0, 32, "https://www.youtube.com/watch?v=") == 0);
		CHECK(!e.title.empty());
		CHECK(e.duration > 0);
		CHECK(e.thumbnail.find("i.ytimg.com/vi/" + e.id + "/mqdefault.jpg") != std::string::npos);
		CHECK(e.formats.empty());   // flat
	}
	CHECK(!ParseMediaJson(Json(5), entries, listTitle));

	// a thumbnail that isn't a web address never reaches curl
	Json odd;
	CHECK(Json::Parse("{\"id\": \"x\", \"extractor_key\": \"Generic\", "
		"\"webpage_url\": \"https://example.com/v\", \"thumbnail\": \"-O\", "
		"\"thumbnails\": [{\"url\": \"--config=/x.jpg\"}]}", odd));
	entries.clear();
	CHECK(ParseMediaJson(odd, entries, listTitle));
	CHECK_EQ(entries[0].thumbnail, std::string(""));

	// the lookup's mixed output: the JSON line, or the error
	std::string lookupError;
	entries.clear();
	CHECK(ParseLookupOutput("WARNING: x\n" + ReadFile("tests/fixtures/search.json"),
		entries, listTitle, lookupError));
	CHECK_EQ(entries.size(), (size_t)3);
	entries.clear();
	CHECK(!ParseLookupOutput("[youtube] x\nERROR: [youtube] abc: Video unavailable\n",
		entries, listTitle, lookupError));
	CHECK_EQ(lookupError, std::string("[youtube] abc: Video unavailable"));
	CHECK(!ParseLookupOutput("", entries, listTitle, lookupError));
	CHECK(lookupError.empty());

	// a channel's entries take its uploader
	Json channel;
	CHECK(Json::Parse("{\"_type\": \"playlist\", \"title\": \"jawed - Videos\", "
		"\"channel\": \"jawed\", \"entries\": [{\"id\": \"jNQXAC9IVRw\", "
		"\"ie_key\": \"Youtube\", \"url\": \"https://www.youtube.com/watch?v=jNQXAC9IVRw\", "
		"\"title\": \"Me at the zoo\"}]}", channel));
	entries.clear();
	CHECK(ParseMediaJson(channel, entries, listTitle));
	CHECK_EQ(entries.size(), (size_t)1);
	CHECK_EQ(entries[0].uploader, std::string("jawed"));
}


static void
TestFormatting()
{
	CHECK_EQ(DurationString(0), std::string(""));
	CHECK_EQ(DurationString(193), std::string("3:13"));
	CHECK_EQ(DurationString(3723), std::string("1:02:03"));
	CHECK_EQ(SizeString(4900000), std::string("4.9 MB"));
	CHECK_EQ(SizeString(813300), std::string("813 kB"));
	CHECK_EQ(SizeString(0), std::string(""));
	CHECK_EQ(CodecName("avc1.640028"), std::string("AVC"));
	CHECK_EQ(CodecName("vp09.00.40.08"), std::string("VP9"));
	CHECK_EQ(CodecName("opus"), std::string("Opus"));
	CHECK_EQ(CodecName("mp4a.40.2"), std::string("AAC"));
	CHECK_EQ(SpeedString(1200000), std::string("1.2 MB/s"));
	CHECK_EQ(EtaString(185), std::string("3:05 left"));
	CHECK_EQ(EtaString(-1), std::string(""));

	MediaFormat f;
	f.vcodec = "vp9";
	f.height = 1080;
	f.fps = 60;
	f.ext = "webm";
	f.size = 4900000;
	CHECK_EQ(f.Label(), std::string("1080p60  VP9  no sound  webm  4.9 MB"));
	f.stream = true;
	CHECK(f.Label().find("(stream)") != std::string::npos);
}


static void
TestTargets()
{
	CHECK(LooksLikeUrl("https://youtu.be/2UnWZMsTwHA"));
	CHECK(LooksLikeUrl("youtu.be/2UnWZMsTwHA"));
	CHECK(LooksLikeUrl("www.youtube.com"));
	CHECK(!LooksLikeUrl("linkin park"));
	CHECK(!LooksLikeUrl("node.js"));
	CHECK_EQ(SearchTarget("  youtu.be/abc "), std::string("https://youtu.be/abc"));
	CHECK_EQ(SearchTarget("linkin park", 10), std::string("ytsearch10:linkin park"));
	CHECK_EQ(SearchTarget("scsearch5:lofi"), std::string("scsearch5:lofi"));
	CHECK_EQ(SearchTarget("what is ytsearch: really"), std::string("ytsearch25:what is ytsearch: really"));
}


static void
TestArgs()
{
	CHECK(SplitArgs("-f \"bv*+ba/b\" -o '%(title)s.%(ext)s'")
		== std::vector<std::string>({"-f", "bv*+ba/b", "-o", "%(title)s.%(ext)s"}));
	CHECK(SplitArgs("a\\ b \"c \\\"d\\\"\" ''") == std::vector<std::string>({"a b", "c \"d\"", ""}));
	CHECK(SplitArgs("   ").empty());
	CHECK_EQ(JoinArgs({"yt-dlp", "-f", "bv*+ba", "it's"}),
		std::string("yt-dlp -f 'bv*+ba' 'it'\\''s'"));
	CHECK(SplitArgs(JoinArgs({"a b", "it's", "x"})) == std::vector<std::string>({"a b", "it's", "x"}));

	std::string info = TrashInfo("/home/u/Videos/Zoo test 100%.webm", 0);
	CHECK(info.compare(0, 13, "[Trash Info]\n") == 0);
	CHECK(info.find("\nPath=/home/u/Videos/Zoo%20test%20100%25.webm\n") != std::string::npos);
	CHECK(info.find("\nDeletionDate=19") != std::string::npos);

	CHECK_EQ(ParseTime("1:02:03"), 3723.0);
	CHECK_EQ(ParseTime("62:03"), 3723.0);
	CHECK_EQ(ParseTime("90"), 90.0);
	CHECK_EQ(ParseTime("1:x"), -1.0);
	CHECK_EQ(ParseTime(""), -1.0);
	CHECK_EQ(ParseTime("1:2:3:4"), -1.0);
	CHECK_EQ(ParseTime("-5"), -1.0);
}


static void
TestVersions()
{
	CHECK(CompareVersions("2026.12.06", "2026.11.30") > 0);
	CHECK(CompareVersions("2026.12.06", "2026.12.6") == 0);    // HaikuPorts drops the 0
	CHECK(CompareVersions("2026.12.06", "2026.12.06.231512") < 0);   // a nightly is newer
	CHECK(CompareVersions("2025.12.31", "2026.01.01") < 0);
	CHECK(CompareVersions("", "2020.01.01") < 0);
	CHECK(CompareVersions("", "") == 0);
	CHECK_EQ(ParseVersion("2026.12.06\n"), std::string("2026.12.06"));
	CHECK_EQ(ParseVersion("2026.12.06.231512\r\n"), std::string("2026.12.06.231512"));
	CHECK_EQ(ParseVersion("Traceback (most recent call last):\n"), std::string(""));
	CHECK_EQ(ParseVersion("sh: yt-dlp: not found"), std::string(""));
	CHECK_EQ(ParseVersion(""), std::string(""));
}


static void
TestDownloadArgs()
{
	ToolSettings tool;
	DownloadOptions video;
	video.outputDir = "/boot/home/Videos";
	video.maxHeight = 720;
	video.container = "mp4";
	video.embedSubtitles = true;
	video.sponsorBlock = "sponsor,selfpromo";
	video.cutStart = "1:00";
	auto args = DownloadArgs(video, "-weird-url", tool);
	CHECK_EQ(args[0], std::string("yt-dlp"));
	CHECK_EQ(After(args, "--js-runtimes"), std::string("quickjs"));   // the first of four
	CHECK_EQ(std::count(args.begin(), args.end(), std::string("--js-runtimes")), 4L);
	CHECK_EQ(After(args, "-P"), std::string("/boot/home/Videos"));
	CHECK_EQ(After(args, "-f"), std::string("bv*[height<=720]+ba/b[height<=720]/bv*+ba/b"));
	CHECK_EQ(After(args, "--merge-output-format"), std::string("mp4"));
	CHECK_EQ(After(args, "--sub-langs"), std::string("en.*"));
	CHECK_EQ(After(args, "--sponsorblock-remove"), std::string("sponsor,selfpromo"));
	CHECK_EQ(After(args, "--download-sections"), std::string("*1:00-inf"));
	CHECK(Contains(args, "--embed-chapters"));
	CHECK(!Contains(args, "-x"));
	// the link can't be taken for an option
	CHECK_EQ(args[args.size() - 2], std::string("--"));
	CHECK_EQ(args.back(), std::string("-weird-url"));

	DownloadOptions renamed;
	renamed.title = "100% a/b \\1";
	args = DownloadArgs(renamed, "u", tool);
	CHECK_EQ(After(args, "-o"), std::string("100%% a-b \\1.%(ext)s"));
	CHECK_EQ(After(args, "(?s)^.*$"), std::string("100% a/b \\\\1"));

	DownloadOptions picked;
	picked.formatId = "248";
	CHECK_EQ(After(DownloadArgs(picked, "u", tool), "-f"), std::string("248+ba/248"));

	DownloadOptions audio;
	audio.type = kTypeAudio;
	audio.audioFormat = "mp3";
	audio.embedThumbnail = true;
	args = DownloadArgs(audio, "u", tool);
	CHECK(Contains(args, "-x"));
	CHECK_EQ(After(args, "-f"), std::string("ba/b"));
	CHECK_EQ(After(args, "--audio-format"), std::string("mp3"));
	CHECK(Contains(args, "--embed-thumbnail"));
	CHECK(!Contains(args, "--embed-subs"));

	DownloadOptions command;
	command.type = kTypeCommand;
	command.command = "--skip-download --write-subs";
	tool.jsRuntime = "";
	tool.cookiesFile = "/boot/home/cookies.txt";
	tool.extraArgs = "--no-mtime";
	args = DownloadArgs(command, "u", tool);
	CHECK(Contains(args, "--skip-download"));
	CHECK(!Contains(args, "-f"));
	CHECK(!Contains(args, "--js-runtimes"));
	CHECK_EQ(After(args, "--cookies"), std::string("/boot/home/cookies.txt"));
	CHECK(Contains(args, "--no-mtime"));

	ToolSettings bundled;
	bundled.command = {"python3", "/apps/PowerTube/yt-dlp"};
	bundled.jsRuntime = "node";
	args = DownloadArgs(DownloadOptions(), "u", bundled);
	CHECK_EQ(args[0], std::string("python3"));
	CHECK_EQ(args[1], std::string("/apps/PowerTube/yt-dlp"));
	CHECK_EQ(After(args, "--js-runtimes"), std::string("node"));
	CHECK_EQ(InfoArgs("x", bundled)[1], std::string("/apps/PowerTube/yt-dlp"));
	bundled.quickjsPath = "/apps/PowerTube/qjs";
	bundled.jsRuntime = "auto";
	CHECK_EQ(After(InfoArgs("x", bundled), "--js-runtimes"),
		std::string("quickjs:/apps/PowerTube/qjs"));

	auto info = InfoArgs("ytsearch5:x", ToolSettings());
	CHECK(Contains(info, "-J"));
	CHECK(Contains(info, "--flat-playlist"));
	CHECK_EQ(info.back(), std::string("ytsearch5:x"));

	DownloadOptions back = DownloadOptions::FromJson(video.ToJson());
	CHECK_EQ(back.maxHeight, 720);
	CHECK_EQ(back.container, std::string("mp4"));
	CHECK_EQ(back.sponsorBlock, std::string("sponsor,selfpromo"));
	CHECK(back.embedSubtitles);
}


static void
TestOutputLines()
{
	Download d;
	std::istringstream log(ReadFile("tests/fixtures/download.log"));
	std::string line;
	double lastPercent = -1;
	bool increasing = true;
	while (std::getline(log, line)) {
		ApplyOutputLine(d, line);
		if (ParseOutputLine(line).kind == OutputLine::kProgress) {
			if (d.percent < lastPercent)
				increasing = false;
			lastPercent = d.percent;
		}
	}
	CHECK(increasing);
	CHECK_EQ(lastPercent, 100.0);
	CHECK_EQ(d.files.size(), (size_t)1);
	CHECK_EQ(d.files[0], std::string("/boot/home/dl3/Me at the zoo.mp3"));
	CHECK(d.log.find("[ExtractAudio]") != std::string::npos);
	CHECK(d.log.find("PT {") == std::string::npos);   // progress isn't logged
	CHECK_EQ(d.phase, std::string("Converting"));

	CHECK_EQ(d.targets.size(), (size_t)1);
	CHECK_EQ(d.targets[0], std::string("/boot/home/dl3/Me at the zoo.m4a"));

	Download partial;
	ApplyOutputLine(partial, "[download] Destination: /v/a.f399.mp4");
	ApplyOutputLine(partial, "[download] Destination: /v/a.f251.webm");
	auto leftovers = LeftoverFiles(partial);
	CHECK(std::find(leftovers.begin(), leftovers.end(), "/v/a.f399.mp4.part") != leftovers.end());
	CHECK(std::find(leftovers.begin(), leftovers.end(), "/v/a.f251.webm.ytdl") != leftovers.end());
	CHECK(std::find(leftovers.begin(), leftovers.end(), "/v/a.f399.mp4") != leftovers.end());
	ApplyOutputLine(partial, "PTDONE /v/a.f399.mp4");
	leftovers = LeftoverFiles(partial);
	CHECK(std::find(leftovers.begin(), leftovers.end(), "/v/a.f399.mp4") == leftovers.end());
	Download back = Download::FromJson(partial.ToJson());
	CHECK_EQ(back.targets.size(), (size_t)2);

	OutputLine error = ParseOutputLine("ERROR: [youtube] xyz: Video unavailable\r");
	CHECK(error.kind == OutputLine::kError);
	CHECK_EQ(error.text, std::string("[youtube] xyz: Video unavailable"));
	OutputLine fragments = ParseOutputLine(
		"PT {\"status\": \"downloading\", \"downloaded_bytes\": 10, \"fragment_index\": 5,"
		" \"fragment_count\": 20}");
	CHECK_EQ(fragments.percent, 25.0);
	CHECK(ParseOutputLine("PT not json").kind == OutputLine::kOther);

	// the log stays bounded
	Download big;
	for (int i = 0; i < 5000; i++)
		ApplyOutputLine(big, std::string(40, 'x'));
	CHECK(big.log.size() <= 64 * 1024);
	CHECK(big.log.back() == '\n');
}


static void
TestQueue()
{
	DownloadList list;
	Download d;
	d.url = "u1";
	int a = list.Add(d).id;
	d.url = "u2";
	int b = list.Add(d).id;
	d.url = "u3";
	d.state = kStateScheduled;
	d.startAt = 1000;
	int c = list.Add(d).id;
	CHECK(a != b && b != c);

	auto start = list.ToStart(1, 500);
	CHECK(start == std::vector<int>({a}));
	list.Find(a)->state = kStateRunning;
	CHECK(list.ToStart(1, 500).empty());
	CHECK(list.ToStart(3, 500) == std::vector<int>({b}));       // c not due yet
	CHECK(list.ToStart(3, 1000) == std::vector<int>({b, c}));
	CHECK(list.ToStart(0, 500).empty());   // at least one, and one runs

	list.Find(b)->state = kStateDone;
	list.Find(b)->files = {"/x/y.mp4"};
	std::string saved = list.Save();
	DownloadList loaded;
	CHECK(loaded.Load(saved));
	CHECK_EQ(loaded.Items().size(), (size_t)3);
	CHECK(loaded.Recover().empty());
	CHECK(loaded.Find(a)->state == kStateQueued);
	CHECK_EQ(loaded.Find(b)->files[0], std::string("/x/y.mp4"));
	CHECK_EQ(loaded.Find(c)->startAt, (time_t)1000);
	Download next;
	next.url = "u4";
	CHECK(loaded.Add(next).id > c);   // ids aren't reused
	loaded.ClearFinished();
	CHECK(loaded.Find(b) == NULL);
	CHECK(loaded.Remove(a));
	CHECK(!loaded.Remove(a));
	CHECK(!loaded.Load("not json"));

	// a crash leaves "running" ones with their yt-dlp's pid: Recover hands it back once
	DownloadList crashed;
	Download running;
	running.url = "u";
	running.state = kStateRunning;
	running.pid = 4242;
	crashed.Add(running);
	DownloadList reloaded;
	CHECK(reloaded.Load(crashed.Save()));
	CHECK(reloaded.Recover() == std::vector<int>({4242}));
	CHECK(reloaded.Items()[0].state == kStateQueued);
	CHECK(reloaded.Recover().empty());
	CHECK_EQ(loaded.Items().size(), (size_t)2);   // kept on failure
}


static void
TestFinish()
{
	Download done;
	done.log = std::string(10000, 'x') + "\nlast line\n";
	done.pid = 99;
	FinishDownload(done, 0, false, 100);
	CHECK(done.state == kStateDone);
	CHECK_EQ(done.pid, 0);
	CHECK_EQ(done.percent, 100.0);
	CHECK_EQ(done.finished, (time_t)100);
	CHECK(done.log.size() <= 4096);   // only the end is kept
	CHECK(done.log.find("last line") != std::string::npos);

	Download cancelled;
	FinishDownload(cancelled, 143, true, 100);   // stopped wins over the status
	CHECK(cancelled.state == kStateCancelled);
	CHECK(cancelled.error.empty());

	Download failed;
	failed.log = std::string(10000, 'y');
	FinishDownload(failed, 1, false, 100);
	CHECK(failed.state == kStateFailed);
	CHECK_EQ(failed.error, std::string("yt-dlp stopped with status 1"));
	CHECK_EQ(failed.log.size(), (size_t)10000);   // kept whole, to see why

	Download missing;
	FinishDownload(missing, 127, false, 100);
	CHECK(missing.error.find("Python 3") != std::string::npos);

	Download withError;
	withError.error = "Video unavailable";
	FinishDownload(withError, 1, false, 100);
	CHECK_EQ(withError.error, std::string("Video unavailable"));
}


static void
TestTemplates()
{
	auto defaults = DefaultTemplates();
	CHECK(defaults.size() >= 3);
	for (const CommandTemplate& t : defaults)
		CHECK(!SplitArgs(t.args).empty());
	std::vector<CommandTemplate> back;
	CHECK(LoadTemplates(SaveTemplates(defaults), back));
	CHECK_EQ(back.size(), defaults.size());
	CHECK_EQ(back[0].args, defaults[0].args);
}


static void
TestProcess()
{
	// the pipe never leaks into another child: a long-running one started meanwhile
	// mustn't keep a short one from ending
	Job longJob;
	CHECK(longJob.Start({"sh", "-c", "sleep 3"}));
	Job quick;
	CHECK(quick.Start({"sh", "-c", "echo quick"}));
	auto startQuick = std::chrono::steady_clock::now();
	for (int i = 0; i < 300 && !quick.Done(); i++)
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK(quick.Done());
	CHECK(std::chrono::steady_clock::now() - startQuick < std::chrono::seconds(2));
	longJob.Stop();

	std::vector<std::string> lines;
	std::atomic<int> status{-100};
	{
		Process p;
		CHECK(p.Start({"sh", "-c", "printf 'a\\rb\\nc'; echo err >&2"},
			[&](const std::string& l) { lines.push_back(l); },
			[&](int s) { status = s; }));
		for (int i = 0; i < 200 && status == -100; i++)
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	CHECK_EQ(status.load(), 0);
	CHECK(lines == std::vector<std::string>({"a", "b", "cerr"}) || lines
		== std::vector<std::string>({"a", "b", "c", "err"}));

	// Stop() ends the whole group, children included
	std::atomic<int> stopped{-100};
	Process sleeper;
	CHECK(sleeper.Start({"sh", "-c", "sleep 30 & sleep 30; wait"}, nullptr,
		[&](int s) { stopped = s; }));
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	auto begin = std::chrono::steady_clock::now();
	sleeper.Stop();
	for (int i = 0; i < 300 && stopped == -100; i++)
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK(stopped != -100);
	CHECK(sleeper.Stopped());
	CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(3));

	// a Job collects for the UI to poll
	Job job;
	job.SetKeepOutput(true);
	CHECK(job.Start({"sh", "-c", "echo x; echo y; exit 2"}));
	int jobStatus = -100;
	for (int i = 0; i < 200 && !job.Done(&jobStatus); i++)
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK_EQ(jobStatus, 2);
	CHECK(job.TakeLines() == std::vector<std::string>({"x", "y"}));
	CHECK(job.TakeLines().empty());
	CHECK_EQ(job.Output(), std::string("x\ny\n"));
	Job missing;
	missing.Start({"/no/such/program"});
	for (int i = 0; i < 200 && !missing.Done(&jobStatus); i++)
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	CHECK_EQ(jobStatus, 127);
}


int
main()
{
	TestJson();
	TestVideoInfo();
	TestSearch();
	TestChooseFormats();
	TestFormatting();
	TestTargets();
	TestArgs();
	TestVersions();
	TestDownloadArgs();
	TestOutputLines();
	TestQueue();
	TestFinish();
	TestTemplates();
	TestProcess();
	printf("%d checks, %d failed\n", sChecks, sFailures);
	return sFailures == 0 ? 0 : 1;
}
