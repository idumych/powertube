// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Runs a program (yt-dlp, curl) in its own process group and hands its output to
// a callback line by line, from a thread of its own. No Haiku headers.
#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <sys/types.h>
#include <thread>
#include <vector>

class Process {
public:
	typedef std::function<void(const std::string& line)> LineHandler;
	typedef std::function<void(int status)> ExitHandler;

	Process() = default;
	~Process();   // stops it and waits for the reader

	// Start args (args[0] found in PATH) with stdout and stderr on one pipe. onLine
	// gets each line, then onExit the exit status (-1 if it died or didn't start,
	// 127 if the program wasn't found), both from the reader thread.
	bool Start(const std::vector<std::string>& args, LineHandler onLine,
		ExitHandler onExit, const std::string& workDir = "");
	void Stop();                   // SIGTERM to the whole group
	bool Running() const { return fRunning; }
	bool Stopped() const { return fStopped; }

	// Run to the end, collecting stdout only; the exit status, -1 if it didn't run
	static int Run(const std::vector<std::string>& args, std::string& output);

private:
	void _Read(int fd, LineHandler onLine, ExitHandler onExit);

	pid_t fPid = -1;
	std::thread fReader;
	std::atomic<bool> fRunning{false};
	std::atomic<bool> fStopped{false};
};


// A Process whose output is collected for the UI to pick up when it likes (a window
// polls it from a timer), so the reader thread never waits on a window's port.
class Job {
public:
	bool Start(const std::vector<std::string>& args, const std::string& workDir = "");
	void Stop() { fProcess.Stop(); }
	bool Stopped() const { return fProcess.Stopped(); }

	std::vector<std::string> TakeLines();   // new lines since the last call
	std::string Output();                   // everything, if keepOutput
	bool Done(int* status = nullptr);          // finished, and its exit status
	void SetKeepOutput(bool keep) { fKeepOutput = keep; }

private:
	std::mutex fLock;
	std::vector<std::string> fLines;
	std::string fOutput;
	bool fKeepOutput = false;
	bool fDone = false;
	int fStatus = -1;
	Process fProcess;   // last, so it's stopped and joined before the buffers go
};
