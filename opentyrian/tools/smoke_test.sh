#!/bin/sh
# PC smoke test of the port (OpenTyrian, our patches, port/ and port/SDL.h; not the ByteBoi's display, buttons, SD or
# audio output): the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted
# sessions on Tyrian 2.1 (tools/get_data.sh), on a virtual clock whose time() starts at 2000-01-01 (runs repeat).
#   stack        no function's stack frame over 16 KB (the device's main task has 24; patch 05)
#   opl          the OPL synth (tools/opl_test.c) at 11025 Hz: every block's highest note with vibrato (patch 03)
#   file         a user file whose writing failed part way keeps the old one (tools/file_test.c, patch 02)
#   title        the title menu shown, its music mixed
#   held-across  A held from the title into the next menu selects once (a tap and a hold end on the same screen)
#   play         a new game (full game, episode 1, normal), the first level: moving, firing, the sidekicks, its menu
#   menu-kept    C+B (Escape) released B first: the C still held is no Return in the menu it opened (port/input.c)
#   save-load    saved to slot 1 from the Game Menu, loaded back from the title: the same Game Menu
#   cut-bak      a power cut between a save's renames (only tyrian.sav.bak): the save loads (patch 02)
#   cut-tmp      a cut while writing (a partial tyrian.sav.tmp beside tyrian.sav): the save loads, the .tmp unread
#   power        a power-off in a level resumes once at the next start (the Game Menu before it, as the game's death);
#                at the Game Menu, there; at the title, nothing (port/resume.c, patch 06)
#   power-shop   a power-off in the shop's item list resumes the game as before the shop (no free item)
#   power-between a power-off after a level's end (the harness' complete step), on its end-of-level screen drawing
#                and waiting for a key: resumed at the next level's Game Menu, its map the next places (patch 08)
#   soak         SOAK_MINUTES (120) of game time of the buttons at random, seeded by SOAK_SEED (by default the
#                time, printed: SOAK_SEED=<n> repeats a run); a session the game's own Quit ends runs again for the
#                time left
# UNSIGNED_CHAR=1 builds with -funsigned-char, as the ESP32's char: the same screens.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
[ -z "$UNSIGNED_CHAR" ] || VARIANT=asan-uchar
[ -f "$ROOT/data/tyrian1.lvl" ] || { echo "no opentyrian/data: opentyrian/tools/get_data.sh" >&2; exit 1; }
sh "$ROOT/tools/patch_opentyrian.sh" "$B/opentyrian-src"
cmake -S "$ROOT/tools/pc" -B "$B/opentyrian-pc-$VARIANT" -DOT_SRC="$B/opentyrian-src" -DSANITIZE=ON \
	-DUNSIGNED_CHAR="$([ -n "$UNSIGNED_CHAR" ] && echo ON || echo OFF)" >/dev/null 2>&1
cmake --build "$B/opentyrian-pc-$VARIANT" -j"$(nproc)" 2>&1 | grep -E "error|warning: unused" >&2 || true
[ -x "$B/opentyrian-pc-$VARIANT/opentyrian-pc" ] || fail "build failed"

# The game runs in the ByteBoi's main task (24 KB, sdkconfig.defaults): no function's frame over 16 KB (GCC's own
# figures, -fstack-usage, the PC build's: about the ESP32's; the PC's 8 MB stack would never show it)
big=$(find "$B/opentyrian-pc-$VARIANT" -name '*.su' -exec cat {} + | awk -F'\t' '$2 > 16384 { print "  " $1 " " $2 }')
[ -z "$big" ] || fail "stack frames over 16 KB:
$big"
echo "ok   stack: no frame over 16 KB"

# The OPL synth at the port's rate: high notes with vibrato (patch 03's overflow), UBSan
gcc -m32 -std=gnu17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -I"$ROOT/port" -I"$B/opentyrian-src/src" \
	"$ROOT/tools/opl_test.c" "$B/opentyrian-src/src/opl.c" -lm -o "$B/opentyrian-pc-$VARIANT/opl_test" &&
	"$B/opentyrian-pc-$VARIANT/opl_test" || fail "opl: the synth at 11025 Hz"
echo "ok   opl: high notes with vibrato"

# A user file whose writing failed part way keeps the old one (patch 02)
mkdir -p "$B/opentyrian-pc-$VARIANT/file_test.d" && rm -rf "$B/opentyrian-pc-$VARIANT/file_test.d"/* &&
	gcc -m32 -std=gnu17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -I"$ROOT/port" \
	-I"$B/opentyrian-src/src" "$ROOT/tools/file_test.c" "$B/opentyrian-src/src/file.c" "$ROOT/port/saves.c" -o "$B/opentyrian-pc-$VARIANT/file_test" &&
	ASAN_OPTIONS=detect_leaks=0 "$B/opentyrian-pc-$VARIANT/file_test" "$B/opentyrian-pc-$VARIANT/file_test.d" ||
	fail "file: a failed write put in place"
echo "ok   file: a failed write leaves the old file"

RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
mkdir "$RUN/save"
LOG="$RUN/log"
# field <state name> <field>: from the last STATE line of that name
field() { awk -v n="$1" -v f="$2" '$1 == "STATE" && $2 == n { for (i = 3; i <= NF; i++) { split($i, kv, "="); if (kv[1] == f) v = kv[2] } } END { print v }' "$LOG"; }
# run <script> [<seconds>]: one session, its stderr appended to $LOG; it may take that long (600) of the host's time
run() {
	if ! (cd "$RUN" && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		timeout "${2:-600}" "$B/opentyrian-pc-$VARIANT/opentyrian-pc" "$ROOT/data" "$RUN/save" "$(echo $1)" \
		>>"$RUN/stdout" 2>>"$LOG"); then
		tail -40 "$LOG" >&2
		fail "the session did not end cleanly"
	fi
}

# The title menu: its screen (pinned: the menu as drawn, in its palette), music playing
TITLE_SCREEN=1a42953b
run "300 state:title end"
[ "$(field title screen)" = $TITLE_SCREEN ] || fail "title menu: screen $(field title screen), not $TITLE_SCREEN"
audio=$(field title audio)
[ "${audio%%/*}" -gt 0 ] || fail "no sound mixed by the title"
echo "ok   title: menu shown, ${audio%%/*} samples of sound"

# A tap and a hold of A (Space) on Start New Game end on the same screen: one selection
run "300 2:A 90 state:tapped end"
run "300 90:A state:held end"
[ "$(field tapped screen)" != $TITLE_SCREEN ] || fail "A on the title selected nothing"
[ "$(field held screen)" = "$(field tapped screen)" ] || fail "A held selected again (screen $(field held screen), tapped $(field tapped screen))"
echo "ok   held-across: one selection"

# Menus: title A (Start New Game), A (1 Player Full Game), A (Episode 1), A (Normal): the Game Menu
NEW_GAME="300 2:A 90 2:A 90 2:A 90 2:A 150"
# Game Menu: DOWN x4 is Play Next Level, A the map's first place: in the level
PLAY_LEVEL="2:DOWN 15 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:A 90 2:A 300"
# Game Menu: DOWN x4 is Play Next Level, A the map's first place (the level); its menu: MENU, DOWN x4 Return to Game
run "$NEW_GAME 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:A 90 2:A 300 state:level
	60:UP+A 60:LEFT+A 60:RIGHT+A+B 30:DOWN+B 2:C 60 state:played
	2:MENU 60 state:paused 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:A 60 120:LEFT+A state:resumed end"
[ "$(field level screen)" != "$(field played screen)" ] || fail "play: the screen didn't change"
[ "$(field paused screen)" != "$(field resumed screen)" ] || fail "play: its menu didn't close"
level_audio=$(field level audio) played_audio=$(field played audio)
[ "${played_audio%%/*}" -gt "${level_audio%%/*}" ] || fail "play: no sound while playing"
echo "ok   play: the first level, its menu"

# C+B (MENU, Escape) released B first: the C left held is no Return in the menu Escape opened, until released
run "$NEW_GAME $PLAY_LEVEL 30:MENU 90 state:menu-ref end"
run "$NEW_GAME $PLAY_LEVEL 30:MENU 30:C 60 state:menu-kept end"
[ "$(field menu-kept screen)" = "$(field menu-ref screen)" ] || fail "menu-kept: C left from C+B acted in the menu ($(field menu-kept screen), not $(field menu-ref screen))"
echo "ok   menu-kept: C held from C+B ignored"

# Game Menu: DOWN x3 Options, A, DOWN Save, A, A slot 1, C (Return) saves under the name shown (none)
SAVE="2:DOWN 15 2:DOWN 15 2:DOWN 15 2:A 90 2:DOWN 15 2:A 90 2:A 90 2:C 90"
# Title: DOWN Load Game, A, A slot 1: the Game Menu as saved
LOAD="300 2:DOWN 15 2:A 90 2:A 150"
SAVES="$RUN/save/opentyrian"
run "$NEW_GAME state:menu $SAVE state:saved end"
[ -f "$SAVES/tyrian.sav" ] || fail "save-load: no tyrian.sav"
leftovers=$(ls "$SAVES" | grep -E '\.(tmp|bak)$' || true)
[ -z "$leftovers" ] || fail "save-load: left $leftovers"
run "$LOAD state:loaded end"
[ "$(field loaded screen)" = "$(field menu screen)" ] || fail "save-load: loaded $(field loaded screen), saved at $(field menu screen)"
echo "ok   save-load: slot 1"

cp "$SAVES/tyrian.sav" "$RUN/tyrian.sav.good"
mv "$SAVES/tyrian.sav" "$SAVES/tyrian.sav.bak"
run "$LOAD state:loaded-bak end"
[ "$(field loaded-bak screen)" = "$(field menu screen)" ] || fail "cut-bak: the save after a cut between renames didn't load"
cmp -s "$SAVES/tyrian.sav" "$RUN/tyrian.sav.good" || fail "cut-bak: tyrian.sav not put back"
echo "ok   cut-bak: put back and loaded"

head -c 700 "$RUN/tyrian.sav.good" >"$SAVES/tyrian.sav.tmp"
run "$LOAD state:loaded-tmp end"
[ "$(field loaded-tmp screen)" = "$(field menu screen)" ] || fail "cut-tmp: the save beside a partial .tmp didn't load"
echo "ok   cut-tmp: the partial .tmp left unread"

# A power-off in a level (port/resume.c, patch 06): the next start resumes it once, as the game's own death does, at
# the Game Menu before the level as at its start; the start after that shows the title. At the Game Menu: saved and
# resumed there. At the title: nothing to resume.
run "$NEW_GAME $PLAY_LEVEL 60:UP+A power"
run "300 state:resumed end"
run "300 state:after end"
run "$NEW_GAME power"
run "300 state:resumed-menu end"
run "300 power"
[ "$(grep -c '^RESUME stored' "$LOG")" = 2 ] || fail "power: $(grep -c '^RESUME stored' "$LOG") of 2 power-offs (level, menu) stored the game"
[ "$(grep -c '^RESUME none' "$LOG")" = 1 ] || fail "power: the title's power-off stored a game"
[ "$(grep -c 'Resume: loading slot 11' "$RUN/stdout")" = 2 ] || fail "power: not resumed by each power-off's next start only"
[ "$(field power screen)" != "$(field menu screen)" ] || fail "power: not in the level"
[ "$(field resumed screen)" = "$(field menu screen)" ] || fail "power: resumed $(field resumed screen), not the Game Menu $(field menu screen)"
[ "$(field after screen)" = $TITLE_SCREEN ] || fail "power: the start after the resume shows $(field after screen), not the title"
[ "$(field resumed-menu screen)" = "$(field menu screen)" ] || fail "power: resumed from the Game Menu $(field resumed-menu screen)"
echo "ok   power: a level and the Game Menu resumed once, the title not"

# A power-off in the shop's item list (Upgrade Ship, A on Ship Type, the cursor moved): the resume has the ship and
# cash of before, as leaving the list without buying (the highlighted item is worn on approval only)
run "$NEW_GAME 2:DOWN 15 2:DOWN 15 2:A 90 2:A 90 2:DOWN 30 2:DOWN 30 power"
run "300 state:resumed-shop end"
[ "$(field resumed-shop screen)" = "$(field menu screen)" ] || fail "power-shop: resumed $(field resumed-shop screen), not the Game Menu as before the shop $(field menu screen)"
echo "ok   power-shop: the item list left unbought"

# A power-off after the first level's end, on the end-of-level screen as it draws and as it waits for a key (no
# frames: patch 08's port_game_loop in the wait): the Game Menu after the level, its Play Next Level map not the
# first level's
NEXT_MAP="2:DOWN 15 2:DOWN 15 2:DOWN 15 2:DOWN 15 2:A 90"
run "$NEW_GAME $NEXT_MAP state:first-map end"
first_map=$(field first-map screen)
for wait in 30 600; do
	: >"$LOG"
	run "$NEW_GAME $PLAY_LEVEL complete $wait power"
	grep -q "^RESUME stored" "$LOG" || fail "power-between: nothing stored $wait frames after the level's end"
	run "300 $NEXT_MAP state:next-map end"
	[ "$(field next-map screen)" != "$first_map" ] ||
		fail "power-between: $wait frames after the level's end, resumed before the level (its map again)"
done
echo "ok   power-between: resumed after the level, from its end-of-level screen"

# The soak: random buttons from the title, menus included; the game's Quit ends a session early: go on for the rest
echo "soak: $SOAK_MINUTES minutes of game time, SOAK_SEED=$SOAK_SEED"
left=$((SOAK_MINUTES * 60 * 30)) seed=$SOAK_SEED
while [ $left -gt 0 ]; do
	before=$(grep -c '^STATE' "$LOG" || true)
	run "random:$left:$seed state:soak end" $((SOAK_MINUTES * 60 + 600))
	clock=$(awk '$1 == "STATE" { c = $NF } END { sub("clock=", "", c); print c }' "$LOG")
	left=$((left - clock * 30 / 1000 - 1)) seed=$((seed + 1))
done
echo "ok   soak"
echo "smoke test passed"
