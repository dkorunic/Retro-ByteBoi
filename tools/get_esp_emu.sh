#!/bin/sh
# Puts Espressif's ESP32 emulator, esp-emu 1.5.0 (Linux x86_64; Apache-2.0, distributed as binaries), into
# build/esp-emu/ for tools/emu_test.sh, unless it's there already: downloads the release from GitHub and checks it
# against a pinned SHA-256 (the release's SHA256SUMS lists the same) before unpacking it. Elsewhere: install it
# from github.com/espressif/esp-emulator and set ESP_EMU.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
D="$ROOT/build/esp-emu"
VERSION=1.5.0
SHA256=6913e0dca08023ed0e298499a05ef05518feecfca8c6812ca93ebd9fe5adb9c9
[ -x "$D/esp-emu" ] && "$D/esp-emu" --version 2>&1 | grep -q "v$VERSION" && exit 0
[ "$(uname -s)-$(uname -m)" = Linux-x86_64 ] || { echo "esp-emu here is Linux x86_64's: install it yourself and set ESP_EMU" >&2; exit 1; }
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
echo "Downloading esp-emu $VERSION..."
NAME=esp-emu-$VERSION-x86_64-unknown-linux-gnu
curl -sSfL -o "$TMP/esp-emu.tar.gz" "https://github.com/espressif/esp-emulator/releases/download/v$VERSION/$NAME.tar.gz"
echo "$SHA256  $TMP/esp-emu.tar.gz" | sha256sum -c --quiet - || { echo "$NAME.tar.gz doesn't match its pinned SHA-256" >&2; exit 1; }
tar xzf "$TMP/esp-emu.tar.gz" -C "$TMP"
mkdir -p "$D"
cp "$TMP/$NAME/esp-emu" "$D/esp-emu"
