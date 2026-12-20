#!/bin/sh
# Downloads Tyrian 2.1 (freeware since 2004, its author's release; not to be committed) from the mirror OpenTyrian's
# README points at into data/, the files' names in lower case (what the engine opens): what the PC smoke test uses
# and what goes to the SD card's roms/tyrian (tools/make_data.sh). The zip is SHA-256 checked.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT="$ROOT/data"
URL="https://camanis.net/tyrian/tyrian21.zip"
ZIP_SHA256=7790d09a2a3addcd33c66ef063d5900eb81cc9c342f4807eb8356364dd1d9277

if [ -f "$OUT/tyrian1.lvl" ] && [ -f "$OUT/tyrian.exe" ]; then
	echo "data/ already has Tyrian 2.1"
	exit 0
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
curl -fsSL -o "$TMP/tyrian21.zip" "$URL"
got=$(sha256sum "$TMP/tyrian21.zip" | cut -d' ' -f1)
[ "$got" = $ZIP_SHA256 ] || { echo "tyrian21.zip: checksum mismatch: $got" >&2; exit 1; }
unzip -q -d "$TMP/x" "$TMP/tyrian21.zip"
# The zip nests its files in a folder, in upper case
probe=$(find "$TMP/x" -iname tyrian1.lvl | head -1)
[ -n "$probe" ] || { echo "tyrian21.zip: no tyrian1.lvl" >&2; exit 1; }
mkdir -p "$OUT"
for f in "$(dirname "$probe")"/*; do
	[ -f "$f" ] && cp "$f" "$OUT/$(basename "$f" | tr '[:upper:]' '[:lower:]')"
done
[ -f "$OUT/tyrian.exe" ] || { echo "tyrian21.zip: no tyrian.exe" >&2; exit 1; }
echo "data/: Tyrian 2.1 ($(ls "$OUT" | wc -l) files)"
