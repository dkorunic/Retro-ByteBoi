#!/bin/sh
# PC smoke test of the port (NXEngine, our patches and port/; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted sessions on the data
# tools/make_data.sh writes (into build/cavestory-data), on a virtual clock whose time() starts at 2000-01-01.
#   stack         no function's stack frame over 16 KB
#   title         the intro, then the title (its screen pinned), its music mixed
#   nodata        no data files: a message, an exit, no fault
#   stages        a new game: through the intro to Start Point, up to its door and into First Cave; its star
#                 blocks' room (pinned)
#   heap          twelve stages (the harness's stage:N steps) after First Cave: the memory in use under 2.5 MB, no
#                 mixer call over 500 us of CPU
#   play          in Start Point with the Polar Star (the console's giveweapon): A jumps, B fires (its sound)
#   c-combo       C+Right the next weapon, no inventory (C then Right, C then Up neither); C tapped alone the inventory
#   menu-kept     C+B (MENU) pauses, B let go first: the C still held does nothing; A resumes (patch 06's keys)
#   save-load     Start Point's save point writes profile.dat in the save directory; the title's Load lands there
#   cut-bak       a power cut between a save's renames (only profile.dat.bak): the save loads (patch 07)
#   cut-tmp       a cut while writing (a partial profile.dat.tmp beside it): the save loads, the .tmp unread
#   power         a power-off in a stage resumes there once at the next start (port/resume.cpp); the start after
#                 it plays the intro; at the title nothing is stored
#   power-menu    a power-off with the pause screen up stores the game too
#   power-inv     a power-off with the inventory open (an item's text up), or the map, stores the game too
#   resume-stale  a resume file of another build (its version word): refused, the intro
#   resume-cut    a resume file cut short: refused, the intro
#   soak          SOAK_MINUTES (120) of game time of the buttons at random, seeded by SOAK_SEED (by default the
#                 time, printed: SOAK_SEED=<n> repeats a run); a run that ends early is followed by the rest
# UNSIGNED_CHAR=1 builds with -funsigned-char, as the ESP32's char: the same screens.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$(cd "$ROOT/.." && pwd)/build # no "..": the PC platform refuses such a path as FatFs would
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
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
# The mixer's longest call (this thread's CPU, ASan's build): the device's sound task has ~32 ms of queued output to
# mix in, some 50 times this PC's time; Organya's beats are made outside it (port_audio_read: a beat in it took 1.4 ms)
mix=$(field heap mix)
[ "$mix" -lt 500 ] || fail "heap: a mixer call took $mix us of CPU (Organya's beat made in the mixer?)"
echo "ok   heap: $heap bytes in use after twelve stages; the mixer's longest call $mix us of CPU"

# In Start Point with the Polar Star (the console's giveweapon 2): A jumps; B fires (the same run without B mixes
# other sound)
IN="$NEW_GAME console:giveweapon_2 2"
run "$IN state:in 10:A state:jump 4:B 30 state:fire end"
[ "$(field in stage)" = 13 ] && [ "$(field in weapon)" = 2 ] || fail "play: not in Start Point with the Polar Star"
[ "$(field jump y)" != "$(field in y)" ] || fail "play: A didn't jump"
run "$IN state:in 10:A state:jump 4 30 state:nofire end"
[ "$(field fire sound)" != "$(field nofire sound)" ] || fail "play: B made no sound"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "play: a sanitizer report"; }
echo "ok   play: jumped, fired"

# Two weapons (the Polar Star the current one): C+Right the next, in the stage; C tapped alone the inventory (mode 2)
# C then Right (a frame apart), and C then Up (retro-go reports OPTION; its options take the keys): no inventory either
run "$NEW_GAME console:giveweapon_3 console:giveweapon_2 2 state:w0 4:C+RIGHT 20 state:w1 2:C 4:C+RIGHT 20 state:seq \
	2:C 4:OPTION 20 state:opt 4:C 30 state:inv end"
[ "$(field w1 weapon)" != "$(field w0 weapon)" ] || fail "c-combo: C+Right kept weapon $(field w0 weapon)"
[ "$(field w1 mode)" = 1 ] || fail "c-combo: C+Right left the stage (mode $(field w1 mode))"
[ "$(field seq mode)" = 1 ] || fail "c-combo: C then Right: mode $(field seq mode), not the stage's 1"
[ "$(field opt mode)" = 1 ] || fail "c-combo: C then Up (retro-go's options): mode $(field opt mode), not the stage's 1"
[ "$(field inv mode)" = 2 ] || fail "c-combo: C tapped: mode $(field inv mode), not the inventory's 2"
echo "ok   c-combo: next weapon, inventory"

# MENU (C+B: Escape) pauses (paused: GP_PAUSED, 8); B let go first: the C still held does nothing (no inventory, no resume); A resumes
run "$NEW_GAME 10:MENU 30:C 20 state:kept 4:A 20 state:resumed end"
[ "$(field kept paused)" = 8 ] && [ "$(field kept mode)" = 1 ] || fail "menu-kept: paused $(field kept paused), mode $(field kept mode)"
[ "$(field resumed paused)" = 0 ] && [ "$(field resumed mode)" = 1 ] || fail "menu-kept: A didn't resume"
echo "ok   menu-kept: the C held from C+B ignored, A resumed"

# Start Point's save point (right, a jump onto its ledge, DOWN): "Do you want to save?" yes, slot 1. From the title
# (A skips the intro; with a save its cursor starts on Load): Load, slot 1
SAVES="$RUN/save"
PROFILE="$SAVES/profile.dat"
SAVE="20:RIGHT 20:A+RIGHT 30 4:DOWN 60 4:A 60 4:A 60 4:A 100"
LOAD="100 4:A 100 4:A 60 4:A 100"
run "$NEW_GAME $SAVE state:saved end"
[ -f "$PROFILE" ] || fail "save-load: no profile.dat in the save directory"
run "$LOAD state:loaded end"
[ "$(field loaded stage)" = 13 ] && [ "$(field loaded x)" = "$(field saved x)" ] ||
	fail "save-load: loaded stage $(field loaded stage) x $(field loaded x), saved at x $(field saved x)"
ls "$SAVES" | grep -q '\.tmp$\|\.bak$' && fail "save-load: a .tmp or .bak left: $(ls "$SAVES")"
echo "ok   save-load: back where it was saved"

cp "$PROFILE" "$RUN/profile.good"
mv "$PROFILE" "$PROFILE.bak"
run "$LOAD state:loaded-bak end"
[ "$(field loaded-bak stage)" = 13 ] && [ "$(field loaded-bak x)" = "$(field saved x)" ] ||
	fail "cut-bak: the save after a cut between renames didn't load"
cmp -s "$PROFILE" "$RUN/profile.good" || fail "cut-bak: profile.dat not put back"
echo "ok   cut-bak: put back and loaded"
head -c 100 "$PROFILE" >"$PROFILE.tmp"
run "$LOAD state:loaded-tmp end"
[ "$(field loaded-tmp stage)" = 13 ] && [ "$(field loaded-tmp x)" = "$(field saved x)" ] ||
	fail "cut-tmp: the save beside a partial .tmp didn't load"
echo "ok   cut-tmp: the partial .tmp left unread"
rm -f "$PROFILE.tmp"

# A power-off in a stage: the next start resumes there, once; the start after plays the intro; at the title
# nothing is stored
RESUME="$SAVES/resume.dat"
run "$NEW_GAME 20:RIGHT 30 power"
grep -q "RESUME stored" "$LOG" || fail "power: nothing stored in the stage"
[ -f "$RESUME" ] || fail "power: no resume.dat"
cp "$RESUME" "$RUN/resume.good"
run "2 state:resumed end"
[ "$(field resumed stage)" = "$(field power stage)" ] && [ "$(field resumed x)" = "$(field power x)" ] &&
	[ "$(field resumed y)" = "$(field power y)" ] ||
	fail "power: resumed at stage $(field resumed stage) $(field resumed x),$(field resumed y), off at $(field power stage) $(field power x),$(field power y)"
[ -f "$RESUME" ] && fail "power: resume.dat still there once resumed"
run "2 state:after end"
[ "$(field after mode)" = 6 ] || fail "power: the start after the resume: mode $(field after mode), not the intro's 6"
: >"$LOG"
run "550 power"
grep -q "RESUME none" "$LOG" || fail "power: stored at the title"
echo "ok   power: resumed once where it was, nothing stored at the title"

# A power-off with the pause screen up (auto-sleep's usual case): stored, resumed in the stage
: >"$LOG"
run "$NEW_GAME 20:RIGHT 30 4:MENU 20 power"
grep -q "RESUME stored" "$LOG" || fail "power-menu: nothing stored while paused"
run "2 state:resumed end"
[ "$(field resumed stage)" = "$(field power stage)" ] && [ "$(field resumed x)" = "$(field power x)" ] ||
	fail "power-menu: resumed at stage $(field resumed stage) x $(field resumed x), off at x $(field power x)"
echo "ok   power-menu: stored while paused, resumed in the stage"

# A power-off with the inventory open (C tapped: mode 2, the Polar Star's text up), or the map (C+Down: mode 3):
# stored, resumed in the stage where the player stood
for open in "4:C 30" "4:C+DOWN 60"; do
	: >"$LOG"
	run "$NEW_GAME console:giveweapon_2 20:RIGHT 30 state:at $open state:open power"
	[ "$(field open mode)" != 1 ] || fail "power-inv: \"$open\" opened nothing (mode 1)"
	grep -q "RESUME stored" "$LOG" || fail "power-inv: nothing stored in mode $(field open mode)"
	run "2 state:resumed end"
	[ "$(field resumed stage)" = "$(field at stage)" ] && [ "$(field resumed x)" = "$(field at x)" ] ||
		fail "power-inv: resumed at stage $(field resumed stage) x $(field resumed x), off at x $(field at x)"
done
echo "ok   power-inv: stored from the inventory and the map, resumed in the stage"

# A resume file of another build (its version word, after the 4-byte magic), and one cut short: refused, removed,
# the intro
cp "$RUN/resume.good" "$RESUME"
printf '\377\377\377\377' | dd of="$RESUME" bs=1 seek=4 conv=notrunc 2>/dev/null
run "2 state:stale end"
[ "$(field stale mode)" = 6 ] || fail "resume-stale: mode $(field stale mode), not the intro's"
[ -f "$RESUME" ] && fail "resume-stale: resume.dat left"
grep -q "Resume: refused" "$RUN/stdout" || fail "resume-stale: not refused"
echo "ok   resume-stale: refused"
head -c $(($(wc -c <"$RUN/resume.good") / 2)) "$RUN/resume.good" >"$RESUME"
run "2 state:cut end"
[ "$(field cut mode)" = 6 ] || fail "resume-cut: mode $(field cut mode), not the intro's"
echo "ok   resume-cut: refused"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "a sanitizer report"; }

# The soak: random buttons from the start. A run that ends early (a crash ends the test) is followed by the rest
echo "soak: $SOAK_MINUTES minutes of game time, SOAK_SEED=$SOAK_SEED"
left=$((SOAK_MINUTES * 60 * 50)) seed=$SOAK_SEED
while [ $left -gt 0 ]; do
	: >"$LOG"
	echo "  random:$left:$seed"
	run "random:$left:$seed state:soak end" $((left / 50 + 600))
	ms=$(field soak clock)
	[ -n "$ms" ] || ms=$(field exit clock)
	left=$((left - ms * 50 / 1000 - 1)) seed=$((seed + 1))
done
echo "ok   soak"
echo "smoke test passed"
