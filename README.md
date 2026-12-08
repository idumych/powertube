# PowerTube

PowerTube downloads videos and music from YouTube and the many other sites
[yt-dlp](https://github.com/yt-dlp/yt-dlp) knows. It is a native Haiku app for
Renku OS and Haiku. It is modelled on [YTDLnis](https://github.com/deniscerri/ytdlnis),
the yt-dlp downloader for Android, but written from scratch against the Haiku API.
It shares no code with YTDLnis.

![Search results](screenshots/results.png)

| Download options | Queue |
|---|---|
| ![The download window](screenshots/download.png) | ![Two downloads in the queue](screenshots/queue.png) |

| History | Settings |
|---|---|
| ![The history](screenshots/history.png) | ![The Downloads settings](screenshots/settings.png) |

Screenshots: PowerTube on Power Renku 8 (Renku OS x86_64). The videos shown are
the Blender Studio's open movies (CC BY).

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

    pkgman install ./powertube-0.1.0-1-x86_64.hpkg

PowerTube brings its own yt-dlp: the newest release at the time of the build, from
[yt-dlp's releases](https://github.com/yt-dlp/yt-dlp/releases), in
`/boot/system/apps/PowerTube/yt-dlp`. At launch it also asks an installed yt-dlp
(HaikuPorts' `yt_dlp`, or one on the PATH) for its version, and uses that one
instead if it is newer. Settings → yt-dlp shows which one runs.

pkgman also installs Python 3, QuickJS and ffmpeg from HaikuPorts (`python3.14`,
`quickjs_ng`, `ffmpeg6_tools`). Together they need about 200 MB of disk. PowerTube
appears in the Deskbar's Applications menu, and the command is
`powertube [LINK | SEARCH WORDS]`.

On a system with the PowerSnitch firewall (Power Renku), PowerSnitch asks once
whether `python3.14` (yt-dlp) and `curl` (the pictures) may connect.

## Building

On Haiku R1/beta6 or Renku OS, with `haiku_devel`:

    make            # ./PowerTube
    make test       # the core's tests (any OS, no Haiku API)
    make hpkg       # powertube-0.1.0-1-x86_64.hpkg, with yt-dlp fetched and checked

`src/core` is portable C++. It turns options into yt-dlp commands and reads
yt-dlp's JSON, progress lines and errors. `tests/core_test.cpp` checks this core
against real yt-dlp output in `tests/fixtures`. `src/app` holds the Haiku windows.

## Status

| Part | State |
|---|---|
| Look up links, searches, playlists and channels (711 videos) | works (Haiku R1/beta6 and Renku OS x86_64, QEMU) |
| Video, audio, formats, rename, tags, cover | works |
| Command downloads, command templates window | works |
| Queue: progress, cancel, retry (resumes), schedule, start now | works |
| History, Tracker, Trash, log, terminal, settings, About | works |
| Renku OS x86_64 (Power Renku 8, hrev60107) | installed with its dependencies; searches, video and MP3 downloads, queue, history and settings tried |
| Renku arm64, Linux (Cosmoe), V\OS | not built yet |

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
