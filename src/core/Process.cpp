// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#include "Process.h"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>


// stdout (and stderr, if wanted) on a pipe, stdin from /dev/null, its own group
static pid_t
Spawn(const std::vector<std::string>& args, int* outFd, bool withStderr,
	const std::string& workDir)
{
	if (args.empty())
		return -1;
	int fds[2];
	if (pipe(fds) != 0)
		return -1;
	std::vector<char*> argv;
	for (const std::string& a : args)
		argv.push_back(const_cast<char*>(a.c_str()));
	argv.push_back(nullptr);

	pid_t pid = fork();
	if (pid < 0) {
		close(fds[0]);
		close(fds[1]);
		return -1;
	}
	if (pid == 0) {
		setpgid(0, 0);
		int null = open("/dev/null", O_RDWR);
		dup2(null, STDIN_FILENO);
		dup2(fds[1], STDOUT_FILENO);
		dup2(withStderr ? fds[1] : null, STDERR_FILENO);
		close(fds[0]);
		close(fds[1]);
		if (!workDir.empty() && chdir(workDir.c_str()) != 0)
			_exit(126);
		// Python flushes each line, so progress arrives as it happens
		setenv("PYTHONUNBUFFERED", "1", 1);
		execvp(argv[0], argv.data());
		_exit(127);
	}
	setpgid(pid, pid);
	close(fds[1]);
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	*outFd = fds[0];
	return pid;
}


Process::~Process()
{
	Stop();
	if (fReader.joinable())
		fReader.join();
}


bool
Process::Start(const std::vector<std::string>& args, LineHandler onLine, ExitHandler onExit,
	const std::string& workDir)
{
	if (fRunning || fReader.joinable())
		return false;
	int fd;
	fPid = Spawn(args, &fd, true, workDir);
	if (fPid < 0) {
		if (onExit)
			onExit(-1);
		return false;
	}
	fRunning = true;
	fStopped = false;
	fReader = std::thread(&Process::_Read, this, fd, onLine, onExit);
	return true;
}


void
Process::Stop()
{
	if (fRunning && fPid > 0 && !fStopped.exchange(true))
		kill(-fPid, SIGTERM);
}


void
Process::_Read(int fd, LineHandler onLine, ExitHandler onExit)
{
	std::string pending;
	char buffer[8192];
	ssize_t n;
	while ((n = read(fd, buffer, sizeof(buffer))) > 0 || (n < 0 && errno == EINTR)) {
		if (n <= 0)
			continue;
		pending.append(buffer, n);
		size_t start = 0, end;
		// yt-dlp ends progress with \r on terminals; --newline makes them \n
		while ((end = pending.find_first_of("\r\n", start)) != std::string::npos) {
			if (end > start && onLine)
				onLine(pending.substr(start, end - start));
			start = end + 1;
		}
		pending.erase(0, start);
	}
	if (!pending.empty() && onLine)
		onLine(pending);
	close(fd);
	int status = 0;
	while (waitpid(fPid, &status, 0) < 0 && errno == EINTR)
		;
	fRunning = false;
	if (onExit)
		onExit(WIFEXITED(status) ? WEXITSTATUS(status) : -1);
}


int
Process::Run(const std::vector<std::string>& args, std::string& output)
{
	int fd;
	pid_t pid = Spawn(args, &fd, false, "");
	if (pid < 0)
		return -1;
	char buffer[8192];
	ssize_t n;
	while ((n = read(fd, buffer, sizeof(buffer))) > 0 || (n < 0 && errno == EINTR))
		if (n > 0)
			output.append(buffer, n);
	close(fd);
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}


bool
Job::Start(const std::vector<std::string>& args, const std::string& workDir)
{
	return fProcess.Start(args,
		[this](const std::string& line) {
			std::lock_guard<std::mutex> lock(fLock);
			fLines.push_back(line);
			if (fKeepOutput) {
				fOutput += line;
				fOutput += '\n';
			}
		},
		[this](int status) {
			std::lock_guard<std::mutex> lock(fLock);
			fStatus = status;
			fDone = true;
		}, workDir);
}


std::vector<std::string>
Job::TakeLines()
{
	std::lock_guard<std::mutex> lock(fLock);
	std::vector<std::string> taken;
	taken.swap(fLines);
	return taken;
}


std::string
Job::Output()
{
	std::lock_guard<std::mutex> lock(fLock);
	return fOutput;
}


bool
Job::Done(int* status)
{
	std::lock_guard<std::mutex> lock(fLock);
	if (fDone && status != nullptr)
		*status = fStatus;
	return fDone;
}
