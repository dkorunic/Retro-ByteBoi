#!/bin/sh
# Builds PrBoom from the patched retro-go tree (tools/patch_retro_go.sh) with the PC platform layer
# (tools/pc_platform.c) under ASan/UBSan and runs tools/smoke_test.c on Freedoom (tools/get_freedoom.sh): the attract
# mode (title screens, demos), scripted play on several maps with a save and load, every map briefly, the firmware's
# resume (a save at once, then a fresh start with -loadgame) and demo mode (-playdemo), then a soak: SOAK_MINUTES (120)
# of game time of the ByteBoi's buttons pressed at random (a random map every 2 minutes; Doom's menu in reach, its
# Quit too: a run that quits ends early, the next one starts with the time left), seeded by SOAK_SEED (by default
# the time, printed: SOAK_SEED=<n> repeats a run), on both IWADs. 32-bit (-m32), as the
# ESP32: pointer sizes and structure layouts as on the device. Runs in CI.
#   tools/smoke_test.sh <iwad> <demo lump>: demo mode only, that demo (e.g. wads/freedoom2.wad demo4, or your own
#   DOOM2.WAD demo1) played to its end under ASan/UBSan
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
[ $# -eq 0 ] || [ $# -eq 2 ] || { echo "usage: $0 [<iwad> <demo lump>]" >&2; exit 2; }
[ $# -eq 0 ] || DEMO_WAD=$(realpath "$1")
sh "$ROOT/tools/get_freedoom.sh"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
sh "$ROOT/tools/patch_retro_go.sh" "$TMP/rg"
E="$TMP/rg/prboom-go/components/prboom"

# -std=gnu17 as ESP-IDF builds it: PrBoom's thinkers are void (*)() pointers, which C23 (GCC 15's default) reads
# as taking no arguments. -DRETRO_GO=1 as the firmware: PrBoom logs and reports errors (I_Error) through retro-go,
# here tools/pc_shim/rg_system.h (errors on stderr). -fwrapv: Doom's fixed-point maths relies on signed overflow wrapping. Per file, checks for idioms that are
# deliberate (the memory they touch is valid; ASan still checks it):
#   dbopl.c (null): DOSBox's OPL emulator computes member offsets through a null Chip pointer (an offsetof idiom)
#   z_zone.c (pointer-overflow): the zone allocator steps back from a pointer to its header before the NULL check
#   r_plane.c (bounds): visplanes read top[minx-1] and top[maxx+1], the pad fields around the array (killough)
SAN="-fsanitize=address,undefined -fno-sanitize=signed-integer-overflow -fno-sanitize-recover=all"
CFLAGS="-m32 -std=gnu17 -O1 -g -w -fwrapv -DHAVE_CONFIG_H -DRETRO_GO=1 $SAN -I$ROOT/tools/pc_shim -I$ROOT/tools -I$E"
mkdir -p "$TMP/obj"
PIDS=
for f in "$E"/*.c; do
	n=$(basename "$f" .c)
	case $n in
		d_server) continue ;; # PrBoom's standalone network server, with its own main()
		dbopl) X=-fno-sanitize=null ;;
		z_zone) X=-fno-sanitize=pointer-overflow ;;
		r_plane) X=-fno-sanitize=bounds ;;
		*) X= ;;
	esac
	gcc $CFLAGS $X -c "$f" -o "$TMP/obj/$n.o" &
	PIDS="$PIDS $!"
done
for p in $PIDS; do wait "$p"; done # each compile's status: a bare wait ignores failures
gcc $CFLAGS "$TMP"/obj/*.o "$ROOT/tools/pc_platform.c" "$ROOT/tools/smoke_test.c" -lm -o "$TMP/smoke"

# soak <iwad>: the soak's runs (smoke_test.c's soak) for SOAK_MINUTES of game time, each run seeded SOAK_SEED + its number
soak() {
	left=$((SOAK_MINUTES * 60 * 1000)) runs=0 # ms
	while [ "$left" -gt 0 ]; do
		runs=$((runs + 1))
		[ "$runs" -le $((SOAK_MINUTES * 5)) ] || { echo "FAILED: soak: $((SOAK_MINUTES * 5)) runs and time still left" >&2; exit 1; }
		"$TMP/smoke" "$1" soak $(((left + 999) / 1000)) $((SOAK_SEED + runs)) >/dev/null
		left=$((left - $(cat soak.ms)))
	done
}

cd "$TMP" # PrBoom writes its config and savegames to the working directory
export UBSAN_OPTIONS=print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0 # the engine frees little before exiting

if [ -n "$DEMO_WAD" ]; then
	"$TMP/smoke" "$DEMO_WAD" demo "$2" >/dev/null
	exit
fi

for wad in freedoom1 freedoom2; do
	# stdout is the engine's log; results and sanitizer reports go to stderr
	"$TMP/smoke" "$ROOT/wads/$wad.wad" attract >/dev/null
	"$TMP/smoke" "$ROOT/wads/$wad.wad" play >/dev/null
	"$TMP/smoke" "$ROOT/wads/$wad.wad" maps >/dev/null
	"$TMP/smoke" "$ROOT/wads/$wad.wad" resume-store >/dev/null
	"$TMP/smoke" "$ROOT/wads/$wad.wad" resume-load >/dev/null
	"$TMP/smoke" "$ROOT/wads/$wad.wad" demo demo4 >/dev/null # demo mode; Doom II's attract loop skips DEMO4
	soak "$ROOT/wads/$wad.wad"
done
echo "smoke test passed"
