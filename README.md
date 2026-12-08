# Power Tube

Power Tube downloads videos and music from YouTube and the many other sites
[yt-dlp](https://github.com/yt-dlp/yt-dlp) knows. It is a native Haiku app for
Renku OS and Haiku. It is modelled on [YTDLnis](https://github.com/deniscerri/ytdlnis),
the yt-dlp downloader for Android, but written from scratch against the Haiku API.
It shares no code with YTDLnis.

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
  internet shortcut files open in Power Tube as well.
- **Command templates** and a **Terminal** that runs yt-dlp with any options.
- **Settings:**
  - folders for videos, music and commands;
  - default qualities and formats;
  - a file name template;
  - the JavaScript engine yt-dlp uses for YouTube;
  - a cookies file, a speed limit, and more yt-dlp options.

## Needs

yt-dlp, QuickJS and ffmpeg from HaikuPorts. The package pulls them in:
`yt_dlp`, `quickjs_ng`, `ffmpeg6_tools`.

## Building

On Haiku R1/beta6 or Renku OS, with `haiku_devel`:

    make            # ./PowerTube
    make test       # the core's tests (any OS, no Haiku API)
    make hpkg       # powertube-0.1.0-1-x86_64.hpkg

`src/core` is portable C++. It turns options into yt-dlp commands and reads
yt-dlp's JSON, progress lines and errors. `tests/core_test.cpp` checks this core
against real yt-dlp output in `tests/fixtures`. `src/app` holds the Haiku windows.

## Status

| Part | State |
|---|---|
| Look up links, searches, playlists | works (Haiku R1/beta6, QEMU) |
| Video, audio, formats, rename, tags, cover | works |
| Queue: progress, cancel, retry, schedule, start now | works |
| History, Tracker, Trash, log, terminal, settings | works |
| Command downloads, templates window | built, lightly tested |
| Renku OS x86_64 | not run yet (same package) |
| Renku arm64, Linux (Cosmoe), V\OS | not built yet |

## Known issues

- **YouTube's challenge solver:** HaikuPorts' `yt_dlp_ejs` is 0.8.0, and
  yt-dlp 2026.12.06 wants 0.9.0. yt-dlp then warns "n challenge solving failed",
  and some YouTube formats may be missing. The downloads tested still got 1080p.
  Settings → yt-dlp has an opt-in switch, off by default, that lets yt-dlp fetch a
  current solver from GitHub. The real fix is a newer `yt_dlp_ejs` package.
- **Partial files:** removing a cancelled download leaves its `.part` file in the
  folder.
- **About window:** About is a plain alert, because `BAboutWindow` isn't in
  R1/beta6's public headers.

## Licence

MIT. See LICENSE.
