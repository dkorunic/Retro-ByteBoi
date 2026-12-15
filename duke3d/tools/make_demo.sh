#!/bin/sh
# Regenerates duke3d/demo.gif: the firmware's game sources on tools/pc/pc_platform.c (the PC build the smoke test
# uses, without the sanitizers) left alone on the full game's GRP (Plutonium Pak 1.4 or Atomic Edition: the
# shareware's demos are the original 1.3 format, which the engine refuses), whose attract loop plays DEMO1 from
# 20.1 s: its first 20 s. The screen is recorded at 20 FPS on the virtual clock (the script's record step), as the
# ByteBoi shows it; ../../tools/make_demo_gif.py writes the GIF and gifsicle stores only what changes between frames
# (lossless). Needs a 32-bit capable gcc (gcc-multilib), cmake, Python with Pillow, and gifsicle.
#   duke3d/tools/make_demo.sh <full game's DUKE3D.GRP>
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
command -v gifsicle >/dev/null || { echo "gifsicle is not installed" >&2; exit 1; }
[ $# -eq 1 ] && [ -f "$1" ] || { echo "usage: $0 <full game's DUKE3D.GRP>" >&2; exit 2; }
GRP=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
sh "$ROOT/tools/patch_duke.sh" "$B/duke3d-src"
cmake -S "$ROOT/tools/pc" -B "$B/duke3d-pc" -DDUKE_SRC="$B/duke3d-src" >/dev/null
cmake --build "$B/duke3d-pc" -j"$(nproc)" >/dev/null
RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
ln -s "$GRP" "$RUN/DUKE3D.GRP"
SCRIPT="603 record:$RUN/frames.raw 600 end" # frames of 1/30 s: the logos to DEMO1's first frame, then 20 s of it
(cd "$RUN" && "$B/duke3d-pc/duke3d-pc" "$RUN" "$(echo $SCRIPT)" >/dev/null 2>"$RUN/log") || { tail "$RUN/log" >&2; exit 1; }
python3 "$ROOT/../tools/make_demo_gif.py" "$RUN/frames.raw" "$RUN/full.gif"
gifsicle --no-warnings -O3 "$RUN/full.gif" -o "$ROOT/demo.gif"
echo "duke3d/demo.gif: $(wc -c < "$ROOT/demo.gif") bytes"
