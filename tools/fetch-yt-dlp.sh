#!/bin/sh
# fetch-yt-dlp.sh OUT — downloads the yt-dlp zipapp pinned in packaging/yt-dlp.version
# to OUT and checks its SHA-256. Used by every package build (hpkg, deb, AppImage).
set -eu
cd "$(dirname "$0")/.."
. packaging/yt-dlp.version
OUT=$1
if [ -f "$OUT" ] && echo "$YTDLP_SHA256  $OUT" | sha256sum -c - >/dev/null 2>&1; then
	exit 0
fi
mkdir -p "$(dirname "$OUT")"
curl -fsSL -o "$OUT.part" \
	"https://github.com/yt-dlp/yt-dlp/releases/download/$YTDLP_VERSION/yt-dlp"
echo "$YTDLP_SHA256  $OUT.part" | sha256sum -c - >/dev/null || {
	echo "fetch-yt-dlp: checksum mismatch for yt-dlp $YTDLP_VERSION" >&2; rm -f "$OUT.part"; exit 1; }
mv "$OUT.part" "$OUT"
chmod 755 "$OUT"
echo "yt-dlp $YTDLP_VERSION -> $OUT"
