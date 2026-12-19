#!/bin/sh
# Patch 49 (gwenesis's YM2612 on core 1) against the stock ym2612.c, on the PC (-m32 like the ESP32, seconds): the same
# seeded register writes and status reads through both; every status read (core 0's timer copy against the chip's
# own timers) and every sample (the replayed log against the writes applied in place) must match.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
G="$ROOT/retro-go/gwenesis/components/gwenesis"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/gwenesis/components/gwenesis/src" "$TMP/gwenesis/main"
cp -r "$G/src/sound" "$TMP/gwenesis/components/gwenesis/src/"
cp "$ROOT/retro-go/gwenesis/main/main.c" "$TMP/gwenesis/main/"
patch -s -d "$TMP" -p1 -F0 < "$ROOT/patches/49-gwenesis-ym2612-core1.diff"
P="$TMP/gwenesis/components/gwenesis/src/sound"
INC="-I$G -I$G/src/bus -I$G/src/savestate -I$G/src/cpus/M68K -I$G/src/cpus/Z80 -I$G/src/vdp -I$G/src/io"
gcc -m32 -O1 -w -include stdint.h -I"$G/src/sound" $INC "$ROOT/tools/ym2612_test.c" "$G/src/sound/ym2612.c" -lm -o "$TMP/stock"
gcc -m32 -O1 -w -include stdint.h -DPATCHED -I"$P" $INC "$ROOT/tools/ym2612_test.c" "$P/ym2612.c" -lm -o "$TMP/patched"
for seed in 1 2 3 7 42 99 1234 5555; do
    "$TMP/stock" 600 $seed > "$TMP/stock.txt"
    "$TMP/patched" 600 $seed > "$TMP/patched.txt"
    cmp -s "$TMP/stock.txt" "$TMP/patched.txt" || { echo "seed $seed: patch 49 differs from the stock YM2612:" >&2; diff "$TMP/stock.txt" "$TMP/patched.txt" | head >&2; exit 1; }
done
echo "ym2612_test: patch 49 matches the stock YM2612 (8 seeds x 600 frames, reads and samples)" >&2
