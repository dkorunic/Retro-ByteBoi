#!/bin/sh
# Writes Celeste's data for the SD card as <output dir>/roms/celeste/ and <output dir>/celeste-data.zip (the release
# attaches it; unzip at the card's root): upstream's graphics (gfx.bmp, font.bmp) and sound effects (snd*.wav), its
# music converted from Ogg Vorbis to raw 16-bit PCM (mus*.pcm: the device streams it, it has no Ogg decoder), and
# celeste.p8, the launcher's one entry in the Celeste tab. The converter (ogg2pcm.c) is built on stb_vorbis, fetched
# at a pinned commit into build/stb/ (SHA-256 checked).
#   celeste/tools/make_data.sh <output dir>
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
DATA="$ROOT/upstream/data"
[ -f "$DATA/gfx.bmp" ] || { echo "the submodules are empty: git submodule update --init" >&2; exit 1; }
command -v zip >/dev/null || { echo "zip is not installed" >&2; exit 1; }
STB_COMMIT=21866938dc8288aec83f31bb02e655a0d3847cd7
STB_SHA256=97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764
STB="$ROOT/../build/stb"

mkdir -p "$STB"
if [ ! -f "$STB/stb_vorbis.c" ] || [ "$(sha256sum "$STB/stb_vorbis.c" | cut -d' ' -f1)" != $STB_SHA256 ]; then
	curl -fsSL -o "$STB/stb_vorbis.c.part" "https://raw.githubusercontent.com/nothings/stb/$STB_COMMIT/stb_vorbis.c"
	got=$(sha256sum "$STB/stb_vorbis.c.part" | cut -d' ' -f1)
	[ "$got" = $STB_SHA256 ] || { rm -f "$STB/stb_vorbis.c.part"; echo "stb_vorbis.c: checksum mismatch: $got" >&2; exit 1; }
	mv "$STB/stb_vorbis.c.part" "$STB/stb_vorbis.c"
fi
if [ ! -x "$STB/ogg2pcm" ] || [ "$ROOT/tools/ogg2pcm.c" -nt "$STB/ogg2pcm" ]; then
	cc -O2 -w -o "$STB/ogg2pcm" "$ROOT/tools/ogg2pcm.c" "$STB/stb_vorbis.c" -lm
fi

mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
DIR="$OUT/roms/celeste"
rm -rf "$DIR"
mkdir -p "$DIR"
cp "$DATA"/gfx.bmp "$DATA"/font.bmp "$DATA"/snd*.wav "$DIR/"
for f in "$DATA"/mus*.ogg; do
	"$STB/ogg2pcm" "$f" "$DIR/$(basename "$f" .ogg).pcm"
done
echo "Celeste Classic (ccleste): start it from the launcher's Celeste tab" >"$DIR/celeste.p8"
rm -f "$OUT/celeste-data.zip"
(cd "$OUT" && zip -qrX9 celeste-data.zip roms/celeste)
echo "$OUT/celeste-data.zip: $(ls "$DIR" | wc -l) files, $(du -k "$OUT/celeste-data.zip" | cut -f1) KB"
