#!/bin/sh
# PC smoke test of the port (NXEngine, our patches and port/; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted sessions on the data
# tools/make_data.sh writes (into build/cavestory-data), on a virtual clock whose time() starts at 2000-01-01.
#   stack         no function's stack frame over 16 KB
#   title         the intro, then the title (its screen pinned), its music mixed
#   nodata        no data files: a message, an exit, no fault
#   stages        a new game: through the intro to Start Point, up to its door and into First Cave; its star
#                 blocks' room (pinned)
#   heap          twelve stages (the harness's stage:N steps) after First Cave: the memory in use under 2.5 MB
# UNSIGNED_CHAR=1 builds with -funsigned-char, as the ESP32's char: the same screens.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
[ -z "$UNSIGNED_CHAR" ] || VARIANT=asan-uchar
sh "$ROOT/tools/make_data.sh" "$B/cavestory-data" >/dev/null
DATA="$B/cavestory-data/roms/cavestory"
sh "$ROOT/tools/patch_cavestory.sh" "$B/cavestory-src"
cmake -S "$ROOT/tools/pc" -B "$B/cavestory-pc-$VARIANT" -DCS_SRC="$B/cavestory-src" -DSANITIZE=ON \
	-DUNSIGNED_CHAR="$([ -n "$UNSIGNED_CHAR" ] && echo ON || echo OFF)" >/dev/null 2>&1
cmake --build "$B/cavestory-pc-$VARIANT" -j"$(nproc)" 2>&1 | grep -E "error|warning: unused" >&2 || true
[ -x "$B/cavestory-pc-$VARIANT/cavestory-pc" ] || fail "build failed"

# The game runs in the ByteBoi's main task: no function's frame over 16 KB (GCC's own figures, -fstack-usage, the PC
# build's: about the ESP32's; the PC's 8 MB stack would never show it)
big=$(find "$B/cavestory-pc-$VARIANT" -name '*.su' -exec cat {} + | awk -F'\t' '$2 > 16384 { print "  " $1 " " $2 }')
[ -z "$big" ] || fail "stack frames over 16 KB:
$big"
echo "ok   stack: no frame over 16 KB"

RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
mkdir "$RUN/save"
LOG="$RUN/log"
# field <state name> <field>: from the last STATE line of that name
field() { awk -v n="$1" -v f="$2" '$1 == "STATE" && $2 == n { for (i = 3; i <= NF; i++) { split($i, kv, "="); if (kv[1] == f) v = kv[2] } } END { print v }' "$LOG"; }
# session <script> <seconds> <data dir>: one run, stderr appended to $LOG, stdout to $RUN/stdout; its exit status
session() {
	(cd "$RUN" && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		timeout "$2" "$B/cavestory-pc-$VARIANT/cavestory-pc" "$3" "$RUN/save" "$(echo $1)" \
		>>"$RUN/stdout" 2>>"$LOG")
}
# run <script> [<seconds>] [<data dir>]: a session that must end cleanly
run() {
	if ! session "$1" "${2:-600}" "${3:-$DATA}"; then
		tail -40 "$LOG" >&2
		fail "the session did not end cleanly"
	fi
}
sanitizer_clean() { ! grep -q "runtime error\|AddressSanitizer" "$LOG"; }

# The title after the intro (King's scene, 5 s): its screen (pinned), then 6 s of its music (theme.org: most samples
# not silent)
TITLE_SCREEN=6b0d842b
run "500 state:title 300 state:music end"
[ "$(field title mode)" = 7 ] || fail "title: mode $(field title mode), not the title's 7"
[ "$(field title screen)" = $TITLE_SCREEN ] || fail "title: screen $(field title screen), not $TITLE_SCREEN"
a=$(field title audio) b=$(field music audio)
sounding=$(( ${b%%/*} - ${a%%/*} )) samples=$(( (${b##*/} - ${a##*/}) * 2 ))
[ $sounding -gt $((samples / 2)) ] || fail "title: $sounding of $samples samples of music not silent"
echo "ok   title: shown, its music playing ($sounding of $samples samples)"

mkdir "$RUN/empty"
if session "70 end" 60 "$RUN/empty"; then fail "nodata: the game ran without its data"; fi
grep -q "failed to open" "$RUN/stdout" || fail "nodata: no message"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "nodata: a sanitizer report"; }
echo "ok   nodata: said so, exited"

# A new game (A at the title's New): the transmission and Kazuma's text (A through it) to Start Point; left, a jump
# onto the left ledge, one right onto the middle one below the door, DOWN: First Cave
NEW_GAME="100 4:A 100 $(i=0; while [ $i -lt 40 ]; do printf '4:A 60 '; i=$((i + 1)); done)"
START_DOOR="12:LEFT 25:A+LEFT 30 25:A+RIGHT 20:RIGHT 30 state:door 4:DOWN 150 state:cave"
# Then the room of First Cave's star blocks (tile 44, 10; copied into the tile set from a sprite sheet of other
# colours, port/sdl.c's SDL_DisplayFormat): the screen pinned
STARS_SCREEN=acdb0126
run "$NEW_GAME $START_DOOR stage:12:44:10 60 state:stars end"
[ "$(field door stage)" = 13 ] || fail "stages: not in Start Point (stage $(field door stage))"
[ "$(field cave stage)" = 12 ] || fail "stages: the door led to stage $(field cave stage), not First Cave"
[ "$(field stars screen)" = $STARS_SCREEN ] || fail "stages: the star blocks' room $(field stars screen), not $STARS_SCREEN"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "stages: a sanitizer report"; }
echo "ok   stages: Start Point's door to First Cave, its star blocks"

# Twelve stages of other tile sets, backdrops and characters (Mimiga Village, Egg Corridor, Grasstown, Sand Zone,
# Core, Outer Wall, Labyrinth I, Main Artery, Final Cave, Reservoir, Plantation, Waterway): the memory in use stays
# under 2.5 MB (the sprite sheets a stage loaded are freed at the next: patch 05)
STAGES=""
for s in 11 2 6 10 47 53 9 31 63 15 56 48; do STAGES="$STAGES stage:$s:10:10 100"; done
run "$NEW_GAME $START_DOOR $STAGES state:heap end"
[ "$(field heap stage)" = 48 ] || fail "heap: not in the Waterway (stage $(field heap stage))"
heap=$(field heap heap)
[ "$heap" -lt 2621440 ] || fail "heap: $heap bytes in use after twelve stages, over 2.5 MB"
echo "ok   heap: $heap bytes in use after twelve stages"
