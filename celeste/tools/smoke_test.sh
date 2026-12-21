#!/bin/sh
# PC smoke test of the port (ccleste, our patches and port/; not the ByteBoi's display, buttons, SD or audio output):
# the firmware's sources built 32-bit with ASan and UBSan on tools/pc/pc_platform.c, scripted sessions on the data
# tools/make_data.sh writes (into build/celeste-data), on a virtual clock whose time() starts at 2000-01-01 (runs
# repeat).
#   stack         no function's stack frame over 16 KB
#   title         the title screen shown, its music mixed
#   partial-data  a sound effect and a music file missing: the same title, each named in the log, no fault
#   slowsd        every file read 50 ms slow (over a frame): the title's frames on time (no read holds the game up;
#                 the sound thread never reads: the PC platform aborts on that), sound mixed
#   fade-out      music(-1, 500), the big chest's: the music fades out over the whole 500 ms, then is silent and
#                 the reader stops reading its file
#   held-across   A held from the title into the first room: as A pressed afresh there (one jump, nothing stuck)
#   play          moving, jumping, dashing in the first room: the screen changes, the dash's sound is mixed
#   pause         C pauses (the screen holds), C again plays on
#   menu-kept     C+B (MENU) released B first: the C still held is no pause
#   power         a power-off in a room resumes there once at the next start: its first frame the one at the
#                 power-off; the start after it shows the title; at the title nothing is stored (port/resume.c)
#   resume-stale  a resume file of another build (its version word): refused, the title
#   cut-bak       a power cut between the resume file's renames (only resume.sav.bak): it resumes
#   cut-tmp       a cut while writing it (a partial resume.sav.tmp beside resume.sav): it resumes, the .tmp unread
#   resume-quiet  a power-off with the music off resumes without music (not the title's, asked for at the start)
#   soak          SOAK_MINUTES (120) of game time of the buttons at random, seeded by SOAK_SEED (by default the
#                 time, printed: SOAK_SEED=<n> repeats a run)
# UNSIGNED_CHAR=1 builds with -funsigned-char, as the ESP32's char: the same screens.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/../build"
fail() { echo "FAIL: $*" >&2; exit 1; }
VARIANT=asan
SOAK_MINUTES=${SOAK_MINUTES:-120}
SOAK_SEED=${SOAK_SEED:-$(date +%s)}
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
echo "ok   slowsd: frames on time, sound mixed, ${late} ms of slow reads on the reader thread"

# A fade out over 500 ms (the big chest's): sound for all of it (stereo samples), then silence, and no more reads
# (slowsd:1 counts them in late=; it read and dropped the file's blocks for as long as the ring took to drain)
run "90 slowsd:1 state:fade0 music:-1:500 30 state:fading 30 state:faded 30 state:quiet end" 60
a0=$(field fade0 audio) a1=$(field faded audio) a2=$(field quiet audio)
heard=$(( ${a1%%/*} - ${a0%%/*} ))
[ $heard -ge $((22050 * 2 * 42 / 100)) ] || fail "fade-out: $heard samples of sound, under 420 ms of the 500 ms fade"
[ "${a2%%/*}" = "${a1%%/*}" ] || fail "fade-out: sound after the fade ended"
[ "$(field quiet late)" = "$(field faded late)" ] || fail "fade-out: the music file still read after the fade ($(field faded late) -> $(field quiet late) ms)"
echo "ok   fade-out: $heard samples over the fade, then silence and no reads"

# A held from the title (its start) into the first room, against A pressed again before the player appears there
run "90 302:A state:held-long end"
run "90 2:A 60 240:A state:held-again end"
run "90 2:A 300 state:held-none end"
[ "$(field held-long screen)" = "$(field held-again screen)" ] || fail "held-across: A held from the title ($(field held-long screen)) isn't A pressed afresh ($(field held-again screen))"
[ "$(field held-long screen)" != "$(field held-none screen)" ] || fail "held-across: A in the room did nothing"
echo "ok   held-across: as a fresh press"

# The first room: right, a jump, a dash up and right; the same without the dash's sound (snd3.wav)
ROOM="90 2:A 150"
PLAY="$ROOM 30:RIGHT 2:A 20 2:B+RIGHT+UP 30"
run "$ROOM 82 state:still end"
run "$PLAY state:played end"
cp -r "$DATA" "$RUN/nodash"
rm "$RUN/nodash/snd3.wav"
run "$PLAY state:played-nodash end" 600 "$RUN/nodash"
[ "$(field played screen)" != "$(field still screen)" ] || fail "play: the screen didn't change"
[ "$(field played sound)" != "$(field played-nodash sound)" ] || fail "play: the dash's sound wasn't mixed"
echo "ok   play: moved, jumped, dashed, its sound mixed"

run "$ROOM state:running 2:C 30 state:paused 30 state:paused-on 2:C 30 state:unpaused end"
[ "$(field paused screen)" != "$(field running screen)" ] || fail "pause: no pause screen"
[ "$(field paused-on screen)" = "$(field paused screen)" ] || fail "pause: the game went on while paused"
[ "$(field unpaused screen)" != "$(field paused-on screen)" ] || fail "pause: C again didn't play on"
echo "ok   pause: held, then on"

run "$ROOM 30:MENU 90 state:menu-ref end"
run "$ROOM 30:MENU 30:C 60 state:menu-kept end"
[ "$(field menu-kept screen)" = "$(field menu-ref screen)" ] || fail "menu-kept: C left from C+B paused"
echo "ok   menu-kept: C held from C+B ignored"

# A power-off in the room: the next start resumes there, once; at the title nothing to keep
SAVES="$RUN/save"
run "$PLAY power"
POWER_SCREEN=$(field power screen)
run "1 state:resumed end"
run "90 state:after end"
run "90 power"
[ "$(grep -c '^RESUME stored' "$LOG")" = 1 ] || fail "power: the room's power-off didn't store the game, or the title's did"
[ "$(grep -c '^RESUME none' "$LOG")" = 1 ] || fail "power: the title's power-off stored a game"
[ "$(field resumed screen)" = $POWER_SCREEN ] || fail "power: resumed at $(field resumed screen), powered off at $POWER_SCREEN"
[ "$(field after screen)" = $TITLE_SCREEN ] || fail "power: the start after the resume shows $(field after screen), not the title"
echo "ok   power: resumed once where it was, the title not stored"

# The resume file of another build: its version word (bytes 4-7) changed
run "$PLAY power"
cp "$SAVES/resume.sav" "$RUN/resume.good"
printf 'XXXX' | dd of="$SAVES/resume.sav" bs=1 seek=4 conv=notrunc 2>/dev/null
run "90 state:stale end"
[ "$(field stale screen)" = $TITLE_SCREEN ] || fail "resume-stale: $(field stale screen), not the title"
grep -q 'Resume: refused' "$RUN/stdout" || fail "resume-stale: no refusal logged"
echo "ok   resume-stale: refused, the title"

cp "$RUN/resume.good" "$SAVES/resume.sav.bak"
run "1 state:resumed-bak end"
[ "$(field resumed-bak screen)" = $POWER_SCREEN ] || fail "cut-bak: the resume file after a cut between renames didn't load"
echo "ok   cut-bak: put back and resumed"

cp "$RUN/resume.good" "$SAVES/resume.sav"
head -c 700 "$RUN/resume.good" >"$SAVES/resume.sav.tmp"
run "1 state:resumed-tmp end"
[ "$(field resumed-tmp screen)" = $POWER_SCREEN ] || fail "cut-tmp: the resume file beside a partial .tmp didn't load"
echo "ok   cut-tmp: the partial .tmp left unread"

# The music off (music(-1, 0)) at the power-off: the resumed room has none either
# (the log: no music file opened; the room's sound effects go on)
run "$PLAY music:-1:0 30 power"
: >"$RUN/stdout"
run "30 state:resumed-quiet end"
grep -q 'Resume: loaded' "$RUN/stdout" || fail "resume-quiet: not resumed"
! grep 'Celeste: music .* playing' "$RUN/stdout" >&2 || fail "resume-quiet: music played in a room resumed with the music off"
echo "ok   resume-quiet: no music"

# The soak: random buttons from the title
echo "soak: $SOAK_MINUTES minutes of game time, SOAK_SEED=$SOAK_SEED"
run "random:$((SOAK_MINUTES * 60 * 30)):$SOAK_SEED state:soak end" $((SOAK_MINUTES * 60 + 600))
echo "ok   soak"
echo "smoke test passed"
