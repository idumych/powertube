# Test plan: Power Tube

## Fixtures

Power Tube needs the network: yt-dlp talks to YouTube itself. The tests use a
short public test video:

- "Me at the zoo", 19 seconds: https://youtu.be/jNQXAC9IVRw

Install `yt_dlp`, `quickjs_ng` and `ffmpeg6_tools`. The package requires them.

## Fresh state

Delete these before launch:
- Haiku/Renku: `~/config/settings/PowerTube/`, `~/Videos/Me at the zoo.*`,
  `~/Music/Me at the zoo.*`.

## Feature checks

### lookup
Steps:
1. Type `youtu.be/jNQXAC9IVRw` in the "Link or search" field and press Enter.
2. Wait until the Results tab shows one row.

PASS when OCR of the window shows "Me at the zoo" and "jawed". Save the OCR as
`{p}-lookup.txt`.

### download-video
Steps:
1. Select the row.
2. Choose Downloads → "Download video…". Keep "Best".
3. Click "Download".
4. Wait until the Queue tab is empty and the History tab shows the row.

PASS when `ls ~/Videos` lists `Me at the zoo.webm` (or .mp4/.mkv). Append the
listing to `{p}-files.txt`.

### download-audio
Steps:
1. Select the row.
2. Choose Downloads → "Download audio…". The format is MP3.
3. Click "Download".
4. Wait until it is in the History tab.

PASS when `ls ~/Music` lists `Me at the zoo.mp3`. Append the listing to
`{p}-files.txt`. `ffprobe` should show the artist tag "jawed" and an attached
picture.
