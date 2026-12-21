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
#   play          a new game from the menu: in E1L1, walking moves, firing makes sound
#   pc-speaker    the sound effects switched to the PC speaker play (patch 06)
#   config-kept   a start that fails before the settings are read leaves them (the shutdown writes them)
#   menu-kept     C+B opens the menu in the level, B let go first: the C still held selects nothing
#   held-across   C held from the menu into the level opens no door
#   next-weapon   C+A changes the weapon
#   save-load     the menu's Save Game, walk on, Load Game: back where it was saved
#   cut-bak       a power cut between a save's renames (only savegam0.wl1.bak): the save loads (patch 03)
#   cut-tmp       a cut while writing (a partial savegam0.wl1.tmp beside it): the save loads, the .tmp unread
#   game-over     after the last life is lost the title's menu saves nothing (patch 07)
#   power         a power-off in a level resumes there once at the next start (port/resume.cpp); the start after
#                 it shows the title; at the title nothing is stored
#   power-menu    a power-off with the menu open in the level (its pause) stores the game too (patch 09)
#   power-between a power-off on the intermission (the level ended: the harness' complete step) stores the next
#                 level's start, resumed there (patch 10)
#   resume-stale  a resume file of another build (its version word): refused, the title
#   resume-other  a resume stored with another set (wl6's version word), the next start the shareware: refused
#   soak          SOAK_MINUTES (120) of game time of the buttons at random, seeded by SOAK_SEED (by default the
#                 time, printed: SOAK_SEED=<n> repeats a run); a run the game's Quit ends is followed by the rest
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

# A new game from the menu (C: New Game, the first episode, the default difficulty), in E1L1 facing east: walk; fire
# (the same run without A mixes other sound; soon after: the shot brings the guard behind the door)
NEW_GAME="$START 490 4:C 70 4:C 70 4:C 70 4:C 210"
run "$NEW_GAME state:in 20:UP state:walk 4:A 30 state:fire end"
[ "$(field in map)" = 0 ] || fail "play: not in E1L1 (map $(field in map))"
[ "$(field in x)" != "$(field walk x)" ] || fail "play: did not move"
run "$NEW_GAME state:in 20:UP state:walk 4 30 state:nofire end"
[ "$(field fire sound)" != "$(field nofire sound)" ] || fail "play: firing made no sound"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "play: a sanitizer report"; }
echo "ok   play: walked, fired"

# The Sound menu (the menu's second item): sound effects on the PC speaker (its shot sound plays), then back to AdLib
run "$START 490 4:C 70 4:DOWN 10 4:C 70 4:DOWN 10 4:C 140 state:pc 4:DOWN 10 4:C 140 end"
sanitizer_clean || { tail -20 "$LOG" >&2; fail "pc-speaker: a sanitizer report"; }
echo "ok   pc-speaker: a sound played"

# A start that fails (the decoy set asked for: upstream's Quit, before the settings are read) leaves the settings
# alone: the device's shutdown writes them, the harness at its exit likewise (here: sound effects on the PC speaker)
run "$START 490 4:C 70 4:DOWN 10 4:C 70 4:DOWN 10 4:C 140 end"
cp "$RUN"/save/*.cfg "$RUN/cfg-set"
if session "70 end" 60 "$RUN/two" --game wl6; then fail "config-kept: the incomplete set started"; fi
cmp -s "$RUN"/save/*.cfg "$RUN/cfg-set" || fail "config-kept: a failed start rewrote the settings"
rm "$RUN"/save/*.cfg
echo "ok   config-kept: a failed start left the settings"

# MENU (C+B: Escape) opens the menu in the level; B let go first: the C still held doesn't select its "Back to Game"
run "$NEW_GAME 4:MENU 70 state:menu end"
run "$NEW_GAME 10:MENU 40:C 70 state:kept end"
[ "$(field kept screen)" = "$(field menu screen)" ] || fail "menu-kept: the menu closed"
echo "ok   menu-kept: the menu stays open"

# C (Space, use) held from the difficulty's select into the level, up to the door: it stays shut (a fresh C opens it;
# both runs timed alike: BJ's face moves with the time)
run "$START 490 4:C 70 4:C 70 4:C 70 280:C 30:C+UP 70 state:held end"
run "$START 490 4:C 70 4:C 70 4:C 70 4:C 276 30:UP 70 state:shut 4:C 70 state:opened end"
[ "$(field held x)" = "$(field shut x)" ] || fail "held-across: not at the door (x $(field held x), $(field shut x))"
[ "$(field held screen)" = "$(field shut screen)" ] || fail "held-across: the held C opened the door"
[ "$(field opened screen)" != "$(field shut screen)" ] || fail "held-across: a fresh C didn't open the door"
echo "ok   held-across: no use from a C held into the level"

# C+A (SELECT): the next weapon (knife and pistol held at the start)
run "$NEW_GAME 4:SELECT 30 state:next end"
[ "$(field next weapon)" != "$(field in weapon)" ] || fail "next-weapon: still weapon $(field next weapon)"
echo "ok   next-weapon: $(field in weapon) to $(field next weapon)"

# The menu's Save Game (3 up from Back to Game) in slot 0 at the start, back to the game, walk on, the menu's Load
# Game (4 up), slot 0: back where it was saved
SAVES="$RUN/save"
SAVE0="$SAVES/savegam0.wl1"
LOAD0="4:UP 10 4:UP 10 4:UP 10 4:UP 10 4:C 70 4:C 140"
run "$NEW_GAME state:saved 4:MENU 70 4:UP 10 4:UP 10 4:UP 10 4:C 70 4:C 70 4:C 70 4:C 70 10:UP state:moved 4:MENU 70 $LOAD0 state:loaded end"
[ -f "$SAVE0" ] || fail "save-load: no savegam0.wl1"
[ "$(field moved x)" != "$(field saved x)" ] || fail "save-load: did not move"
[ "$(field loaded x)" = "$(field saved x)" ] || fail "save-load: at x $(field loaded x) after the load, saved at $(field saved x)"
ls "$SAVES" | grep -q '\.tmp$\|\.bak$' && fail "save-load: a .tmp or .bak left: $(ls "$SAVES")"
echo "ok   save-load: back where it was saved"

# From the title: the menu (C), Load Game (3 down), slot 0
TITLE_LOAD="$START 490 4:C 70 4:DOWN 10 4:DOWN 10 4:DOWN 10 4:C 70 4:C 210"
cp "$SAVE0" "$RUN/save0.good"
mv "$SAVE0" "$SAVE0.bak"
run "$TITLE_LOAD state:loaded-bak end"
[ "$(field loaded-bak x)" = "$(field saved x)" ] || fail "cut-bak: the save after a cut between renames didn't load"
cmp -s "$SAVE0" "$RUN/save0.good" || fail "cut-bak: savegam0.wl1 not put back"
echo "ok   cut-bak: put back and loaded"
head -c 100 "$SAVE0" >"$SAVE0.tmp"
run "$TITLE_LOAD state:loaded-tmp end"
[ "$(field loaded-tmp x)" = "$(field saved x)" ] || fail "cut-tmp: the save beside a partial .tmp didn't load"
echo "ok   cut-tmp: the partial .tmp left unread"
rm -f "$SAVE0.tmp"

# The menu opened in a game (Save Game on), back to the game, all lives lost (the shot brings E1L1's guard): from the
# title's menu (C, its cursor on Back to Demo), Save Game (3 up) over slot 0 (A: yes) saves nothing (a dead game's save: no
# weapon, its load drew from a NULL picture; patch 07)
run "$NEW_GAME 4:MENU 70 4:C 70 4:A 420 4:A 420 4:A 420 4:A 420 420 state:over 4:C 70 4:UP 10 4:UP 10 4:UP 10 4:C 70 4:C 70 4:A 70 4:C 70 end"
[ "$(field over screen)" = $TITLE_SCREEN ] || fail "game-over: not at the title after the last life"
cmp -s "$SAVE0" "$RUN/save0.good" || fail "game-over: saved a lost game over slot 0"
echo "ok   game-over: no Save Game out of a game"

# A power-off in the level: the next start resumes there, once (after the signon's key); out of a level nothing is
# stored
RESUME="$SAVES/resume.sav"
RESUMED="$START 210 state:resumed end"
run "$NEW_GAME 10:UP state:walked power"
grep -q "RESUME stored" "$LOG" || fail "power: nothing stored in the level"
[ -f "$RESUME" ] || fail "power: no resume.sav"
cp "$RESUME" "$RUN/resume.good"
run "$RESUMED"
[ "$(field resumed map)" = 0 ] && [ "$(field resumed x)" = "$(field walked x)" ] ||
	fail "power: resumed at map $(field resumed map) x $(field resumed x), powered off at x $(field walked x)"
[ -f "$RESUME" ] && fail "power: resume.sav still there once resumed"
run "$START 490 state:after end"
[ "$(field after screen)" = $TITLE_SCREEN ] || fail "power: the start after the resume shows $(field after screen), not the title"
: >"$LOG"
run "$START 490 power"
grep -q "RESUME none" "$LOG" || fail "power: stored at the title"
echo "ok   power: resumed once where it was, nothing stored at the title"

# A power-off with the menu open in the level (Wolf's pause; auto-sleep's usual case): stored, resumed in the level
: >"$LOG"
run "$NEW_GAME 10:UP state:paused 4:MENU 70 power"
grep -q "RESUME stored" "$LOG" || fail "power-menu: nothing stored with the menu open"
run "$RESUMED"
[ "$(field resumed map)" = 0 ] && [ "$(field resumed x)" = "$(field paused x)" ] ||
	fail "power-menu: resumed at map $(field resumed map) x $(field resumed x), powered off at x $(field paused x)"
echo "ok   power-menu: stored from the menu, resumed in the level"

# A power-off on the intermission, waiting for a key (auto-sleep after a level): the next level loads, its start is
# stored and resumed (E1L2: map 1)
: >"$LOG"
run "$NEW_GAME complete 1400 state:inter power"
[ "$(field inter map)" = -1 ] || fail "power-between: not on the intermission (map $(field inter map))"
grep -q "RESUME stored" "$LOG" || fail "power-between: nothing stored on the intermission"
[ "$(field power map)" = 1 ] || fail "power-between: stored at map $(field power map), not the next level's start"
run "$RESUMED"
[ "$(field resumed map)" = 1 ] || fail "power-between: resumed at map $(field resumed map), not E1L2"
echo "ok   power-between: the next level's start stored, resumed there"

# A resume file of another build (its version word, after the 4-byte magic): refused, removed, the title
cp "$RUN/resume.good" "$RESUME"
printf '\377\377\377\377' | dd of="$RESUME" bs=1 seek=4 conv=notrunc 2>/dev/null
run "$START 490 state:stale end"
[ "$(field stale screen)" = $TITLE_SCREEN ] || fail "resume-stale: $(field stale screen), not the title"
[ -f "$RESUME" ] && fail "resume-stale: resume.sav left"
echo "ok   resume-stale: refused"

# A resume stored with another set: the stored file with the version word a wl6 one has (FNV-1a over the PC's build
# id, "pc", and the extension), started with the shareware: refused (the only set at hand: Wolf4SDL checks a set's
# files against its layout, renamed ones don't pass)
python3 -I - "$RUN/resume.good" "$RESUME" <<'PY'
import struct, sys
def version(ext):
    h = 2166136261
    for c in b"pc" + ext:
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return struct.pack("<I", h)
d = bytearray(open(sys.argv[1], "rb").read())
if d[4:8] != version(b"wl1"):
    sys.exit("resume-other: the stored version word isn't FNV-1a of \"pc\" \"wl1\"")
d[4:8] = version(b"wl6")
open(sys.argv[2], "wb").write(d)
PY
run "$START 490 state:other end"
[ "$(field other map)" = -1 ] && [ "$(field other screen)" = $TITLE_SCREEN ] || fail "resume-other: resumed another set's"
grep -q "Resume: refused" "$RUN/stdout" || fail "resume-other: not refused"
echo "ok   resume-other: refused"

# The soak: random buttons from the title. The game's own Quit is in reach (C+B, then A: yes): a run that quits
# ends early and the next takes the time left
echo "soak: $SOAK_MINUTES minutes of game time, SOAK_SEED=$SOAK_SEED"
left=$((SOAK_MINUTES * 60 * 70)) seed=$SOAK_SEED
while [ $left -gt 0 ]; do
	: >"$LOG"
	echo "  random:$left:$seed"
	run "random:$left:$seed state:soak end" $((left / 70 + 600))
	ms=$(field soak clock)
	[ -n "$ms" ] || ms=$(field exit clock)
	left=$((left - ms * 70 / 1000 - 1)) seed=$((seed + 1))
done
echo "ok   soak"
echo "smoke test passed"
