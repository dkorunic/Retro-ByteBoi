#!/bin/sh
# PC smoke test of the port (Wolf4SDL, our patches and port/; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted sessions on the
# shareware data tools/make_data.sh writes (into build/wolf3d-data), on a virtual clock whose time() starts at
# 2000-01-01 (runs repeat).
#   stack         no function's stack frame over 16 KB
#   title         past the signon screen (a key), the title shown, its music mixed
#   nodata        no data files: upstream's message, an exit, no fault
#   demo          the attract demo plays (the screen changes, frames come, sound mixed)
#   heap          the memory in use once the demo plays: under VSWAP's size + 1 MB (the full game's VSWAP is 1.5 MB)
#   two-sets      --game wl1 beside an incomplete second set (a lone VSWAP.WL6): the shareware plays
# UNSIGNED_CHAR=1 builds with -funsigned-char, as the ESP32's char: the same screens.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
[ -z "$UNSIGNED_CHAR" ] || VARIANT=asan-uchar
sh "$ROOT/tools/make_data.sh" "$B/wolf3d-data" >/dev/null
DATA="$B/wolf3d-data/roms/wolf3d"
sh "$ROOT/tools/patch_wolf3d.sh" "$B/wolf3d-src"
cmake -S "$ROOT/tools/pc" -B "$B/wolf3d-pc-$VARIANT" -DWL_SRC="$B/wolf3d-src" \
	-DWL_OPL_DIR="$ROOT/../retro-go/prboom-go/components/prboom" -DSANITIZE=ON \
	-DUNSIGNED_CHAR="$([ -n "$UNSIGNED_CHAR" ] && echo ON || echo OFF)" >/dev/null 2>&1
cmake --build "$B/wolf3d-pc-$VARIANT" -j"$(nproc)" 2>&1 | grep -E "error|warning: unused" >&2 || true
[ -x "$B/wolf3d-pc-$VARIANT/wolf3d-pc" ] || fail "build failed"

# The game runs in the ByteBoi's main task: no function's frame over 16 KB (GCC's own figures, -fstack-usage, the PC
# build's: about the ESP32's; the PC's 8 MB stack would never show it)
big=$(find "$B/wolf3d-pc-$VARIANT" -name '*.su' -exec cat {} + | awk -F'\t' '$2 > 16384 { print "  " $1 " " $2 }')
[ -z "$big" ] || fail "stack frames over 16 KB:
$big"
echo "ok   stack: no frame over 16 KB"

RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
mkdir "$RUN/save"
LOG="$RUN/log"
# field <state name> <field>: from the last STATE line of that name
field() { awk -v n="$1" -v f="$2" '$1 == "STATE" && $2 == n { for (i = 3; i <= NF; i++) { split($i, kv, "="); if (kv[1] == f) v = kv[2] } } END { print v }' "$LOG"; }
# session <script> <seconds> <data dir> [<the game's options>]: one run, stderr appended to $LOG, stdout to
# $RUN/stdout; its exit status
session() {
	script=$1 secs=$2 data=$3
	shift 3
	(cd "$RUN" && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		timeout "$secs" "$B/wolf3d-pc-$VARIANT/wolf3d-pc" "$data" "$RUN/save" "$(echo $script)" "$@" \
		>>"$RUN/stdout" 2>>"$LOG")
}
# run <script> [<seconds>] [<data dir>] [<the game's options>]: a session that must end cleanly
run() {
	script=$1 secs=${2:-600} data=${3:-$DATA}
	shift $(($# < 3 ? $# : 3))
	if ! session "$script" "$secs" "$data" "$@"; then
		tail -40 "$LOG" >&2
		fail "the session did not end cleanly"
	fi
}
sanitizer_clean() { ! grep -q "runtime error\|AddressSanitizer" "$LOG"; }

# The title, past the signon screen's "Press a key": its screen (pinned: as drawn, in its palette), music
TITLE_SCREEN=a24ddff1
START="70 4:C"
run "$START 490 state:title end"
[ "$(field title screen)" = $TITLE_SCREEN ] || fail "title: screen $(field title screen), not $TITLE_SCREEN"
audio=$(field title audio)
[ "${audio%%/*}" -gt 0 ] || fail "title: no music mixed"
echo "ok   title: shown, ${audio%%/*} samples of sound"

mkdir "$RUN/empty"
if session "70 end" 60 "$RUN/empty"; then fail "nodata: the game ran without its data"; fi
grep -q "No complete .* data files found" "$RUN/stdout" || fail "nodata: no message"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "nodata: a sanitizer report"; }
echo "ok   nodata: said so, exited"

# The attract demo, after the title, credits and high scores
run "$START 2800 state:demo-a 700 state:demo-b end"
[ "$(field demo-a screen)" != "$(field demo-b screen)" ] || fail "demo: the screen held still"
frames=$(( $(field demo-b frame) - $(field demo-a frame) ))
[ $frames -gt 100 ] || fail "demo: $frames frames in 10 s"
a=$(field demo-a audio) b=$(field demo-b audio)
[ "${b%%/*}" -gt "${a%%/*}" ] || fail "demo: no sound"
echo "ok   demo: $frames frames in 10 s, sound mixed"

vswap=$(wc -c <"$DATA/VSWAP.WL1")
heap=$(field demo-a heap)
[ "$heap" -lt $((vswap + 1048576)) ] || fail "heap: $heap bytes in use, over VSWAP's $vswap + 1 MB"
echo "ok   heap: $heap bytes in use (VSWAP $vswap)"

cp -r "$DATA" "$RUN/two"
cp "$DATA/VSWAP.WL1" "$RUN/two/VSWAP.WL6"
: >"$RUN/stdout"
run "$START 490 state:two end" 600 "$RUN/two" --game wl1
[ "$(field two screen)" = $TITLE_SCREEN ] || fail "two-sets: screen $(field two screen), not the title"
grep -q "Game layout: Wolf3d Shareware" "$RUN/stdout" || fail "two-sets: not the shareware"
echo "ok   two-sets: the set asked for"
echo "smoke test passed"
