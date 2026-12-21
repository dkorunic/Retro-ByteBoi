#!/bin/sh
# PC smoke test of the port (ccleste, our patches and port/; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted sessions on the data
# tools/make_data.sh writes (into build/celeste-data), on a virtual clock whose time() starts at 2000-01-01 (runs
# repeat).
#   stack         no function's stack frame over 16 KB
#   title         the title screen shown, its music mixed
#   partial-data  a sound effect and a music file missing: the same title, each named in the log, no fault
#   slowsd        every file read 50 ms slow (over a frame): the title's frames on time (no read holds the game up),
#                 sound mixed
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
[ -z "$UNSIGNED_CHAR" ] || VARIANT=asan-uchar
sh "$ROOT/tools/make_data.sh" "$B/celeste-data" >/dev/null
DATA="$B/celeste-data/roms/celeste"
sh "$ROOT/tools/patch_celeste.sh" "$B/celeste-src"
cmake -S "$ROOT/tools/pc" -B "$B/celeste-pc-$VARIANT" -DCC_SRC="$B/celeste-src" -DSANITIZE=ON \
	-DUNSIGNED_CHAR="$([ -n "$UNSIGNED_CHAR" ] && echo ON || echo OFF)" >/dev/null 2>&1
cmake --build "$B/celeste-pc-$VARIANT" -j"$(nproc)" 2>&1 | grep -E "error|warning: unused" >&2 || true
[ -x "$B/celeste-pc-$VARIANT/celeste-pc" ] || fail "build failed"

# The game runs in the ByteBoi's main task: no function's frame over 16 KB (GCC's own figures, -fstack-usage, the PC
# build's: about the ESP32's; the PC's 8 MB stack would never show it)
big=$(find "$B/celeste-pc-$VARIANT" -name '*.su' -exec cat {} + | awk -F'\t' '$2 > 16384 { print "  " $1 " " $2 }')
[ -z "$big" ] || fail "stack frames over 16 KB:
$big"
echo "ok   stack: no frame over 16 KB"

RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
mkdir "$RUN/save"
LOG="$RUN/log"
# field <state name> <field>: from the last STATE line of that name
field() { awk -v n="$1" -v f="$2" '$1 == "STATE" && $2 == n { for (i = 3; i <= NF; i++) { split($i, kv, "="); if (kv[1] == f) v = kv[2] } } END { print v }' "$LOG"; }
# run <script> [<seconds>] [<data dir>]: one session, its stderr appended to $LOG; it may take that long (600) of
# the host's time
run() {
	if ! (cd "$RUN" && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		timeout "${2:-600}" "$B/celeste-pc-$VARIANT/celeste-pc" "${3:-$DATA}" "$RUN/save" "$(echo $1)" \
		>>"$RUN/stdout" 2>>"$LOG"); then
		tail -40 "$LOG" >&2
		fail "the session did not end cleanly"
	fi
}

# The title: its screen (pinned: as drawn, in its palette), its music playing
TITLE_SCREEN=a42e1ab0
run "90 state:title end"
[ "$(field title screen)" = $TITLE_SCREEN ] || fail "title: screen $(field title screen), not $TITLE_SCREEN"
audio=$(field title audio)
[ "${audio%%/*}" -gt 0 ] || fail "title: no music mixed"
echo "ok   title: shown, ${audio%%/*} samples of sound"

# Missing pieces of data: the game goes on without them, saying so
cp -r "$DATA" "$RUN/partial"
rm "$RUN/partial/snd1.wav" "$RUN/partial/mus10.pcm"
run "90 state:partial end" 600 "$RUN/partial"
[ "$(field partial screen)" = $TITLE_SCREEN ] || fail "partial-data: screen $(field partial screen), not the title's"
grep -q 'snd1\.wav' "$RUN/stdout" || fail "partial-data: snd1.wav's absence not logged"
grep -q 'mus10\.pcm' "$RUN/stdout" || fail "partial-data: mus10.pcm's absence not logged"
echo "ok   partial-data: the title without snd1.wav and mus10.pcm, both logged"

# A slow card: the music's reads make the sound late, the game's frames come on time
run "30 slowsd:50 60 state:slow end"
[ "$(field slow frame)" = "$(field title frame)" ] || fail "slowsd: $(field slow frame) frames shown, $(field title frame) without the delay"
audio=$(field slow audio) late=$(field slow late)
[ "${audio%%/*}" -gt 0 ] || fail "slowsd: no sound mixed"
[ "$late" -gt 0 ] || fail "slowsd: the music read nothing from the card"
echo "ok   slowsd: frames on time, sound mixed, ${late} ms of slow reads on the sound thread"
echo "smoke test passed"
