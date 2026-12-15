#!/bin/sh
# Regenerates demo.gif: tools/demo.c runs PrBoom from the patched retro-go tree with the ByteBoi's screen on the PC
# (tools/pc_platform.c) on Freedoom (tools/get_freedoom.sh): Freedoom: Phase 1's DEMO1 (-playdemo), its first
# SECONDS (all of it is 203 s, a 110 MB GIF: over GitHub's 100 MB file limit). make_demo_gif.py writes the GIF and
# gifsicle stores only what changes between frames (lossless). Needs a 32-bit capable gcc (gcc-multilib), Python
# with Pillow, and gifsicle.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
WAD=freedoom1 DEMO=demo1 SECONDS=20
command -v gifsicle >/dev/null || { echo "gifsicle is not installed" >&2; exit 1; }
sh "$ROOT/tools/get_freedoom.sh"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
sh "$ROOT/tools/patch_retro_go.sh" "$TMP/rg"
E="$TMP/rg/prboom-go/components/prboom"
CFLAGS="-m32 -std=gnu17 -O2 -w -fwrapv -DHAVE_CONFIG_H -DRETRO_GO=1 -I$ROOT/tools/pc_shim -I$ROOT/tools -I$E"
mkdir -p "$TMP/obj"
PIDS=
for f in "$E"/*.c; do
	[ "$(basename "$f")" = d_server.c ] && continue # PrBoom's standalone network server, with its own main()
	gcc $CFLAGS -c "$f" -o "$TMP/obj/$(basename "$f" .c).o" &
	PIDS="$PIDS $!"
done
for p in $PIDS; do wait "$p"; done # each compile's status: a bare wait ignores failures
gcc $CFLAGS "$TMP"/obj/*.o "$ROOT/tools/pc_platform.c" "$ROOT/tools/demo.c" -lm -o "$TMP/demo"
(cd "$TMP" && ./demo "$ROOT/wads/$WAD.wad" $DEMO $SECONDS frames.raw >/dev/null) # PrBoom's config goes to the cwd
python3 "$ROOT/tools/make_demo_gif.py" "$TMP/frames.raw" "$TMP/full.gif"
gifsicle --no-warnings -O3 "$TMP/full.gif" -o "$ROOT/demo.gif"
echo "demo.gif: $(wc -c < "$ROOT/demo.gif") bytes"
