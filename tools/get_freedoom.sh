#!/bin/sh
# Puts Freedoom 0.13.0's freedoom1.wad and freedoom2.wad (BSD licence) into wads/ for the PC tools, unless they are
# there already: downloads the release from GitHub and checks it against the SHA-256 in the release's signed
# CHECKSUM file before unpacking it.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W="$ROOT/wads"
[ -f "$W/freedoom1.wad" ] && [ -f "$W/freedoom2.wad" ] && exit 0
VERSION=0.13.0
SHA256=3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
echo "Downloading Freedoom $VERSION..."
curl -sSfL -o "$TMP/freedoom.zip" "https://github.com/freedoom/freedoom/releases/download/v$VERSION/freedoom-$VERSION.zip"
echo "$SHA256  $TMP/freedoom.zip" | sha256sum -c --quiet - || { echo "freedoom-$VERSION.zip doesn't match its pinned SHA-256" >&2; exit 1; }
mkdir -p "$TMP/unpacked" "$W"
unzip -q "$TMP/freedoom.zip" -d "$TMP/unpacked"
cp "$TMP/unpacked/freedoom-$VERSION/freedoom1.wad" "$TMP/unpacked/freedoom-$VERSION/freedoom2.wad" "$W/"
