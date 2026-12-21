#!/bin/sh
# Writes Cave Story's data (Pixel's freeware, the Aeon Genesis English translation of 1.0.0.6) for the SD card as
# <output dir>/roms/cavestory/ and <output dir>/cavestory-data.zip (the release attaches it; unzip at the card's root):
# the game's data/ folder, what NXEngine's extractor copies out of Doukutsu.exe (music, PixTone sounds, credits
# pictures, wavetable, stage table: cavestory/tools/extract.cpp, built here), NXEngine's own sprites.sif, tilekey.dat
# and smalfont.bmp, and the game's Readme.txt. No Doukutsu.exe on the card: the device leaves the extractor out.
# Fetched into build/cavestory-dl/ (SHA-256 checked; later runs reuse it).
#   cavestory/tools/make_data.sh <output dir>
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
for t in curl unzip zip g++; do
	command -v $t >/dev/null || { echo "$t is not installed" >&2; exit 1; }
done
URL=http://www.cavestory.org/downloads/cavestoryen.zip
ZIP_SHA256=aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f
DL="$ROOT/../build/cavestory-dl"
TOOL="$ROOT/../build/cavestory-tools/extract"

mkdir -p "$DL" "$(dirname "$TOOL")"
if [ ! -f "$DL/cavestoryen.zip" ] || [ "$(sha256sum "$DL/cavestoryen.zip" | cut -d' ' -f1)" != $ZIP_SHA256 ]; then
	curl -fsSL -o "$DL/cavestoryen.zip.part" "$URL"
	got=$(sha256sum "$DL/cavestoryen.zip.part" | cut -d' ' -f1)
	[ "$got" = $ZIP_SHA256 ] || { rm -f "$DL/cavestoryen.zip.part"; echo "cavestoryen.zip: checksum mismatch: $got" >&2; exit 1; }
	mv "$DL/cavestoryen.zip.part" "$DL/cavestoryen.zip"
fi
U="$ROOT/upstream"
g++ -std=gnu++2b -O1 -w -I "$ROOT/tools/extract-shim" -I "$U" -o "$TOOL" "$ROOT/tools/extract.cpp" \
	"$U/extract/extractpxt.cpp" "$U/extract/extractfiles.cpp" "$U/extract/extractstages.cpp" "$U/extract/crc.cpp" \
	"$U/stagedata.cpp" "$U/common/misc.cpp" "$U/common/StringList.cpp" "$U/common/BList.cpp"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
unzip -q "$DL/cavestoryen.zip" -d "$TMP"
G="$TMP/CaveStory"
"$TOOL" "$G" 2>"$TMP/extract.log" || { cat "$TMP/extract.log" >&2; echo "extraction failed" >&2; exit 1; }

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
DIR="$OUT/roms/cavestory"
rm -rf "$DIR"
mkdir -p "$DIR"
cp -r "$G/data" "$G/org" "$G/pxt" "$G/endpic" "$G/wavetable.dat" "$G/stage.dat" "$G/Readme.txt" "$DIR/"
cp "$U/sprites.sif" "$U/tilekey.dat" "$U/smalfont.bmp" "$DIR/"
rm -f "$OUT/cavestory-data.zip"
(cd "$OUT" && zip -qrX9 cavestory-data.zip roms/cavestory)
echo "$OUT/cavestory-data.zip: $(find "$DIR" -type f | wc -l) files, $(du -k "$OUT/cavestory-data.zip" | cut -f1) KB"
