#!/bin/sh
# update-yt-dlp.sh — points packaging/yt-dlp.version at yt-dlp's newest release
# (needs gh). Commit the change, then build the packages again.
set -eu
cd "$(dirname "$0")/.."
TAG=$(gh release view -R yt-dlp/yt-dlp --json tagName -q .tagName)
SUM=$(gh release download "$TAG" -R yt-dlp/yt-dlp -p SHA2-256SUMS -O - | awk '$2 == "yt-dlp" {print $1}')
[ -n "$SUM" ] || { echo "update-yt-dlp: no checksum for yt-dlp in $TAG" >&2; exit 1; }
sed -i -e "s/^YTDLP_VERSION=.*/YTDLP_VERSION=$TAG/" -e "s/^YTDLP_SHA256=.*/YTDLP_SHA256=$SUM/" \
	packaging/yt-dlp.version
echo "yt-dlp $TAG"
