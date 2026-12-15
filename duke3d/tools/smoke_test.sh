#!/bin/sh
# PC smoke test of the port (engine, patches, port/ glue; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, then one scripted session on
# the shareware GRP (tools/get_shareware.sh): title, a new game, moving, firing, jumping, the inventory keys, a save
# from the menu with the default name (patch 04), moving on, loading it back. Sound effects and music are mixed.
# Then a power-off (the game stored to resume, patch 11) and a second start that resumes it, then loads the save of
# the first after both power cuts during a save (patch 12): between its renames (only game0.sav.bak) and while
# writing (a partial game0.sav.tmp), and powers off again without a save from the menu (patch 13). A start with
# another GRP's resume record leaves it; a quit from the game's menu writes the config once (patch 18). Then a soak:
# SOAK_MINUTES (120) of game time of the buttons pressed at random, seeded by SOAK_SEED (by default the time, printed:
# SOAK_SEED=<n> repeats a run). Any sanitizer finding fails it, but tools/ubsan.supp's (the engine's idioms,
# with reasons).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
B="$ROOT/../build"
[ -f "$ROOT/data/DUKE3D.GRP" ] || { echo "no duke3d/data/DUKE3D.GRP: duke3d/tools/get_shareware.sh" >&2; exit 1; }
sh "$ROOT/tools/patch_duke.sh" "$B/duke3d-src"
cmake -S "$ROOT/tools/pc" -B "$B/duke3d-pc-asan" -DDUKE_SRC="$B/duke3d-src" -DSANITIZE=ON >/dev/null
cmake --build "$B/duke3d-pc-asan" -j"$(nproc)" >/dev/null

RUN=$(mktemp -d)
trap 'rm -rf "$RUN"' EXIT
cp "$ROOT/data/DUKE3D.GRP" "$RUN/"
[ ! -f "$ROOT/data/DUKE.RTS" ] || cp "$ROOT/data/DUKE.RTS" "$RUN/"
# Menus: A is Enter. New game: episode, skill. MENU then DOWN: from the menu's last item (New Game, then Save Game).
SCRIPT="360 state:title 2:A 20 2:A 20 2:A 20 2:A 150 state:start
60:UP 30 state:walked 10:A 30 state:fired
30:B+UP 30 30:B+DOWN 30 20:B+LEFT 20:B+RIGHT 2:C 30 2:C+LEFT 10 2:C+DOWN 10 2:SELECT 30 60 state:presave
2:MENU 20 2:DOWN 10 2:A 20 2:A 20 2:A 30 state:saved
60:LEFT 30:UP 30 state:moved
2:MENU 20 2:DOWN 10 2:A 20 2:A 20 2:A 60 state:loaded 30:RIGHT 10 power"
LOG="$RUN/log"
# field <state name> <field>: from the first STATE line of that name
field() { awk -v n="$1" -v f="$2" '$1 == "STATE" && $2 == n { for (i = 3; i <= NF; i++) { split($i, kv, "="); if (kv[1] == f) print kv[2] } exit }' "$LOG"; }
fail() { echo "FAIL: $*" >&2; exit 1; }
# run <script> [<seconds>]: one session, its stderr appended to $LOG, its stdout to $RUN/stdout; it may take that
# long (600) of the host's time
run() {
	if ! (cd "$RUN" && ASAN_OPTIONS=detect_leaks=0 \
		UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1:suppressions="$ROOT/tools/ubsan.supp" \
		timeout "${2:-600}" "$B/duke3d-pc-asan/duke3d-pc" "$RUN" "$(echo $1)" >>"$RUN/stdout" 2>>"$LOG"); then
		tail -40 "$LOG" >&2
		echo "FAIL: the session did not end cleanly" >&2
		exit 1
	fi
}
run "$SCRIPT"
[ -f "$RUN/game0.sav" ] || fail "no save written"
leftovers=$(cd "$RUN" && ls *.tmp *.bak 2>/dev/null | grep -v '^duke3d\.tmp$' || true) # duke3d.tmp: the game's own
cp "$RUN/game0.sav" "$RUN/game0.before"
mv "$RUN/game0.sav" "$RUN/game0.sav.bak"
head -c 1000 "$RUN/gameR.sav" >"$RUN/game0.sav.tmp"
# A fresh menu starts at New Game: DOWN twice is Load Game
run "300 state:resumed 30:UP 10 state:after 2:MENU 20 2:DOWN 10 2:DOWN 10 2:A 20 2:A 20 2:A 60 state:reloaded 30:UP 10 power"
# A record of another GRP's game is left for that GRP: neither loaded nor removed
cp "$RUN/resume.txt" "$RUN/resume.ours"
printf 'gameR.sav\nother.grp\n' >"$RUN/resume.txt"
run "30 end"
[ -f "$RUN/resume.txt" ] || fail "another GRP's resume record removed"
mv "$RUN/resume.ours" "$RUN/resume.txt"
# C+B (MENU) opening the menu, B released first: C's B, still held, is no Escape closing it again (port/input.c);
# B again closes it. Then quit from the game's menu (UP from New Game: Quit; A confirms, then past the shareware's
# ordering screens): the game writes its config, then the exit's RG_EVENT_SHUTDOWN (pc_platform.c's atexit) again;
# that wrote the freed config (ASan: heap-use-after-free) before patch 18
run "300 2:MENU 2:B 20 state:menukept 2:B 20 2:MENU 20 2:UP 10 2:A 20 2:A 60 2:A 30 2:A 30 2:A 30 2:A 30 state:notquit end"
grep '^STATE\|^RESUME' "$LOG" >&2
[ "$(field menukept gm)" = 5 ] || fail "B left from C+B closed the menu C+B opened (gm $(field menukept gm))"
[ -z "$(field notquit gm)" ] || fail "Quit in the game's menu did not quit"
grep -q '^\[Screen Setup\]' "$RUN/duke3d.cfg" || fail "the config not written whole after the quit"

[ "$(field start gm)" = 4 ] || fail "no game started (gm $(field start gm))"
[ "$(field start health)" = 100 ] || fail "starting health $(field start health)"
[ "$(field walked x),$(field walked y)" != "$(field start x),$(field start y)" ] || fail "UP did not move"
[ "$(field fired ammo)" -lt "$(field walked ammo)" ] || fail "A did not fire"
[ "$(field saved gm)" = 4 ] || fail "not back in the game after saving (gm $(field saved gm))"
[ "$(field saved ammo)" = "$(field fired ammo)" ] || fail "A, held leaving the menu, fired in the game"
[ "$(field moved x),$(field moved y)" != "$(field presave x),$(field presave y)" ] || fail "did not move after saving"
[ "$(field loaded x),$(field loaded y),$(field loaded ang)" = "$(field presave x),$(field presave y),$(field presave ang)" ] ||
	fail "the load did not restore the saved position"
[ "$(field power audio | cut -d/ -f1)" -gt 0 ] || fail "no sound mixed"
[ "$(field title music)" -gt 0 ] || fail "no music on the title screen"
[ "$(field loaded music)" -gt "$(field start music)" ] || fail "no music in the level"
grep '^Music' "$RUN/stdout" >&2
[ "$(grep -c '^Music: [^ ]*$' "$RUN/stdout")" -ge 2 ] || fail "not the title's and the level's songs"
[ "$(grep -c '^RESUME stored' "$LOG")" = 2 ] || fail "a power-off stored no game"
[ "$(grep -c '^RESUME loading' "$LOG")" = 2 ] || fail "not resumed by the second and the quit's start only"
grep -q '^RESUME loading$' "$LOG" || fail "the resume record is still there: it would resume again"
[ -z "$leftovers" ] || fail "saving left $leftovers"
cmp -s "$RUN/game0.sav" "$RUN/game0.before" || fail "slot 0 not its first save after the resume save and the cuts"
[ ! -e "$RUN/game0.sav.bak" ] || fail "game0.sav.bak not put back"
[ "$(field reloaded x),$(field reloaded y),$(field reloaded ang)" = "$(field presave x),$(field presave y),$(field presave ang)" ] ||
	fail "slot 0 after the power cuts did not load the save"
[ "$(field power ang)" != "$(field loaded ang)" ] || fail "did not turn before the power-off"
for f in gm level x y z ang health ammo; do
	[ "$(field resumed $f)" = "$(field power $f)" ] || fail "resumed $f $(field resumed $f), not $(field power $f)"
done
[ "$(field after x),$(field after y)" != "$(field resumed x),$(field resumed y)" ] || fail "did not move after resuming"

# Soak: random buttons (pc_platform.c's random:) for the time left. The game's own Quit is in reach (its menu: MENU,
# UP, A, A): a session that quits ends early, at its STATE exit line, and the next starts from the title. The saves
# and config the test left are there to load.
echo "soak: $SOAK_MINUTES minutes, seed $SOAK_SEED (SOAK_SEED=$SOAK_SEED repeats it)" >&2
left=$((SOAK_MINUTES * 60 * 1000)) sessions=0 # ms
while [ "$left" -gt 0 ]; do
	sessions=$((sessions + 1))
	[ "$sessions" -le $((SOAK_MINUTES * 5)) ] || fail "soak: $((SOAK_MINUTES * 5)) sessions and time still left"
	echo "soak session $sessions: $(((left + 999) / 1000)) s left" >&2
	run "random:$(((left * 30 + 999) / 1000)):$((SOAK_SEED + sessions)) state:soak end" 7200 # frames of 1/30 s
	last=$(grep '^STATE' "$LOG" | tail -1)
	echo "$last" >&2
	left=$((left - ${last##*clock=}))
done
echo "soak: $sessions sessions" >&2
echo "smoke test passed" >&2
