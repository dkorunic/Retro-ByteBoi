#!/bin/sh
# Writes Wolfenstein 3D's shareware episode (id's v1.4, freely distributable) for the SD card as
# <output dir>/roms/wolf3d/ and <output dir>/wolf3d-shareware.zip (the release attaches it; unzip at the card's root):
# the eight *.WL1 data files with id's READ1ST.TXT and VENDOR.DOC. Fetched into build/wolf3d-dl/ (SHA-256 checked;
# later runs reuse it); the zip holds an ARJ self-extractor split in three, which 7-Zip unpacks.
#   wolf3d/tools/make_data.sh <output dir>
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
for t in curl unzip 7z zip; do
	command -v $t >/dev/null || { echo "$t is not installed" >&2; exit 1; }
done
URL=http://ftp.gamers.org/pub/games/wolf3d/official/1wolf14.zip
ZIP_SHA256=7755d3e6cc8897e9628fa1c13fe24d9657d901af2c3793ae258381431dcc69f2
VSWAP_SHA256=698f217257e2cbb951a4d110ba09140291f38d0121b3784d1d6be59c03a6b47b
DL="$ROOT/../build/wolf3d-dl"

mkdir -p "$DL"
if [ ! -f "$DL/1wolf14.zip" ] || [ "$(sha256sum "$DL/1wolf14.zip" | cut -d' ' -f1)" != $ZIP_SHA256 ]; then
	curl -fsSL -o "$DL/1wolf14.zip.part" "$URL"
	got=$(sha256sum "$DL/1wolf14.zip.part" | cut -d' ' -f1)
	[ "$got" = $ZIP_SHA256 ] || { rm -f "$DL/1wolf14.zip.part"; echo "1wolf14.zip: checksum mismatch: $got" >&2; exit 1; }
	mv "$DL/1wolf14.zip.part" "$DL/1wolf14.zip"
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
unzip -q "$DL/1wolf14.zip" -d "$TMP/zip"
cat "$TMP/zip/WOLF3D1.1" "$TMP/zip/WOLF3D1.2" "$TMP/zip/WOLF3D1.3" >"$TMP/WOLF3D1"
7z x -y -bd -o"$TMP/out" "$TMP/WOLF3D1" >/dev/null
got=$(sha256sum "$TMP/out/VSWAP.WL1" | cut -d' ' -f1)
[ "$got" = $VSWAP_SHA256 ] || { echo "VSWAP.WL1: checksum mismatch: $got" >&2; exit 1; }

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
DIR="$OUT/roms/wolf3d"
rm -rf "$DIR"
mkdir -p "$DIR"
cp "$TMP"/out/*.WL1 "$TMP/out/READ1ST.TXT" "$TMP/zip/VENDOR.DOC" "$DIR/"
rm -f "$OUT/wolf3d-shareware.zip"
(cd "$OUT" && zip -qrX9 wolf3d-shareware.zip roms/wolf3d)
echo "$OUT/wolf3d-shareware.zip: $(ls "$DIR" | wc -l) files, $(du -k "$OUT/wolf3d-shareware.zip" | cut -f1) KB"
