# PowerTube

![PowerTube: Paste a link, keep the video. Screenshots of the history, the download options, the download queue and the search results on Renku OS](docs/hero.png)

PowerTube downloads videos and music from YouTube and the many other sites
[yt-dlp](https://github.com/yt-dlp/yt-dlp) knows. It is a native Haiku app for
Renku OS and Haiku. It is modelled on [YTDLnis](https://github.com/deniscerri/ytdlnis),
the yt-dlp downloader for Android, but written from scratch against the Haiku API.
It shares no code with YTDLnis.

![Search results](docs/screenshots/renku-results.png)

| Download options | Queue |
|---|---|
| ![The download window](docs/screenshots/renku-download.png) | ![Two downloads in the queue](docs/screenshots/renku-queue.png) |

| History | Settings |
|---|---|
| ![The history](docs/screenshots/renku-history.png) | ![The Downloads settings](docs/screenshots/renku-settings.png) |

Screenshots: PowerTube on Power Renku 8 (Renku OS x86_64). The videos shown are
the Blender Studio's open movies (CC BY).

## Screenshots

- Renku OS: the search results, the download window, the queue, the history and
  settings, above.
- VitruvianOS (a BeOS-like OS based on Linux):

  ![PowerTube on VitruvianOS](docs/screenshots/vos-results.png)

- Linux (Cosmoe, X11):

  ![PowerTube on Linux](docs/screenshots/linux-results.png)

## What it does

- **Look up** a link or type a search (YouTube, or yt-dlp's own prefixes like
  `scsearch5:`). Results come with their pictures, length, uploader and date. A
  playlist or channel lists its videos.
- **Download** video, audio or a command:
  - *Video:* best quality, the smallest, a quality cap ("up to 1080p"), or one exact
    format from the list. Choose the container (MP4, WebM, Matroska).
  - *Audio:* MP3, M4A, Opus, FLAC, WAV or as it comes.
  - *Command:* any yt-dlp options, from a command template.
- **Download options:**
  - rename the title and the author;
  - embed subtitles in chosen languages, add chapters, or split by chapters;
  - save the picture, or add it as cover;
  - add title and artist tags;
  - cut out sponsored parts (SponsorBlock);
  - download only a part ("from 1:30 to 2:45");
  - start at a time of day.
- **Queue:** a few downloads at a time (1–5), with progress, speed and time left.
  You can cancel a download, retry it (yt-dlp carries on from its partial file), start
  a scheduled one now, or read its log.
- **History:** open, show in Tracker, download again, move to the Trash. You can
  filter by words or by type, or keep no history at all.
- **Links copied anywhere** go into the link field. `PowerTube LINK` and Tracker's
  internet shortcut files open in PowerTube as well.
- **Command templates** and a **Terminal** that runs yt-dlp with any options.
- **Settings:**
  - folders for videos, music and commands;
  - default qualities and formats;
  - a file name template;
  - the JavaScript engine yt-dlp uses for YouTube;
  - a cookies file, a speed limit, and more yt-dlp options.

## Installing

| Platform | Package | Install |
|---|---|---|
| Haiku R1/beta6, Renku OS x86_64 | `powertube-0.1.1-1-x86_64.hpkg` | `pkgman install ./powertube-0.1.1-1-x86_64.hpkg` |
| Renku OS arm64 | `powertube-0.1.1-1-arm64.hpkg` | `pkgman install ./powertube-0.1.1-1-arm64.hpkg` |
| VitruvianOS 0.6 | `powertube_0.1.1-1_amd64.deb`, `_arm64.deb` | `sudo apt install ./powertube_0.1.1-1_amd64.deb` |
| Linux (glibc 2.39+) | `PowerTube-0.1.1-x86_64.AppImage`, `-aarch64` | `chmod +x PowerTube-0.1.1-x86_64.AppImage`, then run it |

PowerTube brings its own yt-dlp: the newest release at the time of the build, from
[yt-dlp's releases](https://github.com/yt-dlp/yt-dlp/releases). At launch it also asks
an installed yt-dlp (HaikuPorts' `yt_dlp`, or one on the PATH) for its version, and
uses that one instead if it is newer. Settings → yt-dlp shows which one runs.

What it needs from the system:
- **Haiku, Renku:** pkgman installs Python 3, QuickJS and ffmpeg (`python3.14`,
  `quickjs_ng`, `ffmpeg6_tools`), about 200 MB in all. Renku arm64 has no QuickJS
  package, so PowerTube brings its own there.
- **VitruvianOS:** apt installs `python3`, `ffmpeg`, `curl` and Node.js.
- **The AppImage:** the system must have Python 3, ffmpeg and curl, and a JavaScript
  engine (Node.js, Deno, Bun or QuickJS) for YouTube.

PowerTube appears in the Deskbar's Applications menu (on Linux, wherever the AppImage
is). The command is `powertube [LINK | SEARCH WORDS]`.

On a system with the PowerSnitch firewall (Power Renku), PowerSnitch asks once
whether `python3.14` (yt-dlp) and `curl` (the pictures) may connect.

## Building

On Haiku R1/beta6 or Renku OS, with `haiku_devel`:

    make            # ./PowerTube
    make test       # the core's tests (any OS, no Haiku API)
    make hpkg       # powertube-0.1.1-1-x86_64.hpkg, with yt-dlp fetched and checked

`src/core` is portable C++. It turns options into yt-dlp commands and reads
yt-dlp's JSON, progress lines and errors. `tests/core_test.cpp` checks this core
against real yt-dlp output in `tests/fixtures`. `src/app` holds the Haiku windows.

## Status

| Platform | Tried |
|---|---|
| Renku OS x86_64 (Power Renku 8, hrev60107) | installed with its dependencies; searches, video and MP3 downloads, queue, history, settings; the newer-yt-dlp choice |
| Haiku R1/beta6 x86_64 (QEMU) | everything in the list above, during development |
| VitruvianOS 0.6.2 amd64 (QEMU) | installed with apt; search with pictures; the About window |
| Linux x86_64 (Xvfb) | search with pictures, a 1608p video download |
| Renku OS arm64 | see the release notes |
| VitruvianOS arm64, Linux aarch64 | built in CI; the AppImage started on CI's arm64 machine |

## Notes

- **YouTube's challenge solver:** YouTube's pages need a JavaScript "challenge" solved
  before every format can be downloaded. The yt-dlp that PowerTube brings includes the
  current solver, and runs it in whichever JavaScript engine is installed: QuickJS
  (installed with PowerTube on Haiku), Node.js, Deno or Bun. Settings → yt-dlp can
  name one engine.
- **Updating yt-dlp:** `tools/update-yt-dlp.sh` points the build at yt-dlp's newest
  release (`packaging/yt-dlp.version`, with its SHA-256). Between PowerTube releases,
  installing a newer yt-dlp (`pkgman update yt_dlp`) is enough: PowerTube uses it when
  it is newer than its own.
- **Removing downloads:** removing a download that didn't finish (cancelled or
  failed) also deletes its partial files. Retry keeps them and carries on.
- **Formats:** in the format list, a format delivered in pieces (HLS or DASH) is
  marked "(stream)". It is left out when a plain file of the same kind exists.

## Licence

MIT. See LICENSE.
