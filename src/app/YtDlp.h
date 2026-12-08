// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// Which yt-dlp to run. PowerTube ships the newest yt-dlp release next to itself (a
// zipapp run with python3). At launch it also asks an installed yt-dlp (HaikuPorts',
// or one on the PATH) for its version, and uses whichever is newer.
#pragma once

#include "Process.h"

#include <memory>
#include <string>
#include <vector>

// The choice, for every yt-dlp run (any thread)
std::vector<std::string> YtDlpCommand();
std::string YtDlpDescription();   // "yt-dlp 2026.12.06 (PowerTube's own)"
std::string BundledQuickJs();     // the qjs next to the app (Renku arm64), or ""

class YtDlpChooser {
public:
	void Start();                 // until it has decided, the bundled one is used
	bool Poll();                  // true once, when it has decided

private:
	std::string fBundled;         // its path, "" if PowerTube has none (a dev build)
	std::unique_ptr<Job> fBundledJob;
	std::unique_ptr<Job> fSystemJob;
	bool fDecided = false;
};
