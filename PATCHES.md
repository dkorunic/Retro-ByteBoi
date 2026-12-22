# Patches

`tools/build.sh` copies the `retro-go` submodule (never edited in place) to `build/retro-go/`, adds the
`target/byteboi-2` target and applies `patches/*.diff` in name order without fuzz: a patch that no longer fits
fails the build. Duke Nukem 3D's patches to the `chocolate_duke3D` submodule are in `duke3d/patches/`, applied the
same way by `duke3d/tools/patch_duke.sh`, OpenTyrian's to its submodule in `opentyrian/patches/`, by
`opentyrian/tools/patch_opentyrian.sh`, ccleste's (Celeste) in `celeste/patches/`, by
`celeste/tools/patch_celeste.sh`, Intenseflow's (Wolfenstein 3D) in `wolf3d/patches/`, by
`wolf3d/tools/patch_wolf3d.sh`, and NXEngine's (Cave Story; imported as released in `cavestory/upstream`, not a
submodule) in `cavestory/patches/`, by `cavestory/tools/patch_cavestory.sh`. Each patch's header says why it exists.

## retro-go and Doom (`patches/`)

- 01-04: the target's registration, run-time choice of SD interface (SPI or SDMMC), a WAD picker when Doom
  starts without a file (from the time Doom was the only app; the launcher passes one), and the renderer's
  hot functions in internal RAM.
- 05-09: engine bugs the PC smoke test found, all bad reads: patch headers read misaligned from the embedded
  `prboom.wad`, a flag defined as 1 byte but read as 4, the sky and wall renderers reading past their trig
  tables, the status bar's ammo colour reading past `maxammo` with the fist or chainsaw.
- 10-12: auto-sleep, the battery warning and shutdown, resume (an immediate save, `G_SaveGameNow`, and a record
  of the WADs; the next boot loads it with `-loadgame`), and the statistics line in the log with a meaningful
  `BUSY`. The power-off switches the ByteBoi off (with ESP-IDF 5 it crashed and restarted instead; 38 and Duke's
  likewise).
- 13-15: from a review of the device code: the SDMMC lines' internal pull-ups (v2.6's SD data line has no
  external one), a save whose final write to the card failed no longer counts as saved, and the wait for the
  next tic sleeps (with the target's 1 kHz FreeRTOS tick) and is counted as waiting in `BUSY`.
- 16: savegames survive a power cut while being written: written whole to `<name>.tmp`, the old file kept as
  `<name>.bak` until the new one is in place, and put back from it when needed.
- 17: the hardware revision, read at boot as ByteBoi-Library does (eFuse; for a v1.x, whether v1.0's I/O
  expander answers on I2C); a v1.0 is refused, in every app (since 38: switched off at once).
- 18: the auto-sleep time as a setting (Off, 1, 5, 15, 30 minutes; 5 by default), as the stock firmware's.
- 19: with all 8 sound channels busy, a new sound replaces the oldest one, not always channel 0's.
- 20: from a second review: dimming and undimming the screen no longer stall the game for up to half a second,
  and Doom's argument list has room to spare.
- 21: from a review of the multi-app firmware: with the launcher's "Startup: Launcher" a game stored at an
  auto-sleep resumes at the next power-on (it waited for a later Doom start, with any WAD); every app releases
  the screen and speaker pins Doom's power-off holds (target config.h); a key held down no longer keeps the
  ByteBoi on after an empty battery's power-off.
- 22: no battery warning or shutdown in Doom on a v1.1, whose battery reading was an estimate (until 32).
- 23: the `duke3d` app in `rg_tool.py`'s app table, and its launcher tab (its images, `duke3d/launcher/`, our own
  art, are added to the launcher's by `tools/patch_retro_go.sh`).
- 24: retro-core without SNES, Atari Lynx, Game & Watch and ColecoVision, to make room for Duke Nukem 3D, and without
  PC Engine.
- 25: the display's SPI mode as a target setting (`RG_SCREEN_SPI_MODE`): the ByteBoi's ST7789, without a CS
  line, runs in mode 3, as in ByteBoi-Library.
- 26: Doom's tic clock in 64 bits: it overflowed 10 minutes after power-on, then every ~20 minutes, jumping back
  (a burst of game tics; during a screen wipe, a hang).
- 27: sound effects read when first played and freed once unused, not all held in memory from start-up.
- 28-30: from a third review: zipped WADs (loaded whole into memory) no longer crash on sounds and levels whose
  data sits at an odd address; a resume works without a `retro-go/saves/doom` folder; a key held down no longer
  keeps the ByteBoi awake; sounds no longer get lost when started as another channel ends, and long ones play to
  their end.
- 31: sound sent while retro-go's menu changes the volume or rate waits for it, rather than being dropped with an
  error.
- 32: the battery read as ByteBoi-Library reads it (2.x at the ADC's 2.5 dB range, 1.1 and uncalibrated chips with
  its fits to the counts), and Doom's warning and shutdown at its thresholds, on every revision.
- 33: from a review: Doom's sounds can be stopped (a far or removed thing's sound no longer plays to its end);
  retro-go's Speed 0.5x, below the speaker's lowest output rate, goes back to 1x.
- 34: a frame goes out over SPI while Doom draws the next one (retro-go waited for the whole ~31 ms transfer after
  every frame), as in Duke Nukem 3D; the low-battery icon now blinks everywhere on the screen.
- 35: Doom's sound task rests at power-off and quit, as Duke's, instead of spinning a CPU core until the end.
- 36: Doom's mixer plays every sample: it skipped the lowest one (value 0) as if silent, clipping loud sounds,
  and centred them a step off.
- 37: from a review: Doom's music player locked against its sound task (a song change could free a song the other
  core was playing: a crash), its clock no longer jumps when the speed changes (a burst of game tics), and a sound
  without a sample rate is refused rather than held forever.
- 38: auto-sleep and the empty battery's power-off in the launcher and the emulators ("Auto sleep" in their
  options, 5 minutes by default; dimmed 10 s before); a v1.0 switched off before anything drives its pins as a
  2.x's; its I2C probe frees a bus a reset left held.
- 39: waiting for the display to take a frame (Doom's and Duke Nukem 3D's, every frame) sleeps instead of keeping
  a CPU core busy for up to a whole transfer.
- 40: Doom and Duke Nukem 3D auto-sleep and switch off on an empty battery in retro-go's menus too (and Doom's WAD
  picker): left in one, the ByteBoi ran its battery down. Doom saves the game to resume as usual; Duke can't save
  from a menu and switches off without the save after 15 s. The other apps with their own power-off (OpenTyrian,
  Celeste, Wolfenstein 3D, Cave Story: they store the game to resume) are listed beside Doom and Duke, so 38's doesn't
  also run in them (it switched off without the resume, and their options showed "Auto sleep" twice); an app that
  sets its own and isn't listed stops with a panic.
- 41: the Game Boy emulator writes the cartridge's save before an auto-sleep or empty-battery power-off (it did
  only when MENU opened retro-go's menu: an in-game save made since was lost).
- 42: the music synth's buffer holds 256 samples, not a second's (88 KB of PSRAM in Doom, 44 KB in Duke).
- 43: the log's statistics line also gives the least stack left among the other tasks (`TASKS:`), which the
  emulator test checks: Doom's sound task had 608 bytes of its 2 KB left; 3 KB now.
- 44: the full-screen HUD's weapon list read past the ammo arrays for the fist and chainsaw, as the status bar did
  before patch 08 (the smoke test's soak found it).
- 45: retro-go's Speed refuses 0.5x, which took every app's sound rate under the internal DAC's minimum (19532 Hz):
  ESP-IDF logged an error and set a bad clock divider anyway, so the sound came out wrong.
- 46: Doom's WAD pickers honour the "Auto sleep" setting (it was read only once the game started: in a picker the
  ByteBoi slept after 5 minutes, even with it off).
- 47: loading a game from the menu during a title demo crashed when the demo is viewed from player 2 (Freedoom 2's
  second, a co-op recording): the game kept the demo's view of a player the save doesn't have (upstream's; the smoke
  test's soak found it).
- 48: the Genesis emulator's busiest code (memory bus, video chip, FM sound chip, the CPUs' main loops) runs from the
  ESP32's internal RAM rather than through the cache it shares with the game's ROM.
- 49: the Genesis's FM sound chip (YM2612) is emulated on the second core, a frame behind, while the first emulates
  the next frame; it was about a third of each frame's time (Golden Axe ran at ~60% speed). Games still read its
  timers exactly as before (`tools/ym2612_test.sh` compares both). A PAL game's frame of sound no longer writes past
  its buffer.
- 50: the Genesis's video memory (64 KB) is in the ESP32's internal RAM, the finished frame in PSRAM: the frame took
  the internal RAM first and left the video memory, read at random for every line drawn, to PSRAM.
- 51: the Genesis's 68000 finds each instruction's code and timing through a table less than half the size (a
  16-bit number per opcode into the ~1700 distinct pairs, written by `tools/m68k_tables.py` when the tree is
  patched, which checks it against the originals): less for the shared cache to hold. It covers every opcode now:
  the original stopped short of line F, whose opcodes read past its end.
- 52: zipped games unpack correctly on the ByteBoi's ESP32 (rev 1): the unzip used the inflate built into the chip's
  ROM, which lacks the fix for that chip's PSRAM bug, and some zips (Golden Axe, Gley Lancer) came out wrong, the
  same bytes every time: the games' own checksum check stopped them at a red screen. retro-go's bundled copy is
  used now, and the unpacked file is checked against the zip's CRC-32 (a damaged file is refused, not run).
- 53: OpenTyrian (`opentyrian/`) is an app rg_tool.py builds and a launcher tab, Tyrian, listing `roms/tyrian`'s
  `tyrian.exe` only (the whole name, patch 55's match: Tyrian 2.1's DOS tools are `.exe` too; the more-games image
  only: the tab shows where the app's partition is).
- 54: Celeste (`celeste/`) likewise: an app and a launcher tab, Celeste, listing `roms/celeste`'s `celeste.p8`.
- 55: Wolfenstein 3D (`wolf3d/`) likewise: an app and a launcher tab listing each data set's `VSWAP` file in
  `roms/wolf3d` (`VSWAP.WL6`, `.WL3`, `.SOD`, `.WL1`, `.SDM`: patch 57's order). A set's files all share its extension, so a tab's
  list may name whole files (a name with a dot), and its field is 64 bytes (32 held 31 characters); the entries a
  tab finds are logged.
- 56: Cave Story (`cavestory/`) likewise: an app and a launcher tab, Cave Story, listing `roms/cavestory`'s
  `stage.dat` (patch 55's whole-name match).
- 57: the tabs of Duke Nukem 3D, Tyrian, Celeste, Wolfenstein 3D and Cave Story (one game each) are one line, the
  game's name, and A starts it: no file list, no file menu (its Resume game is retro-go's save states, which these
  ports don't use). The line stands for the best file found under the tab's folder: the earliest of the tab's names
  (Wolfenstein's sets, best first), the largest of those (Duke's GRPs are all `DUKE3D.GRP`: the full game wins);
  the game gets its path as before. Recent and Favorites start them at once too.
- 58: Doom's sound task at the display task's priority, 6 (was 2), both on core 1: below it, converting a full frame
  (most of the core) held the mixing up past the output's buffers, as measured with Tyrian's (games/common) on a
  device. Equal, FreeRTOS alternates them each 1 ms tick; not above, or a mixer slower than the output would starve
  the display and the buttons.

The target's flash runs in QIO mode (four data lines, DIO's two; `target/byteboi-2/sdkconfig`), for every app.

## Duke Nukem 3D (`duke3d/patches/`)

The `duke3d` app is its platform layer (`duke3d/port/`: display, input, sound, file paths in place of the SDL
ones) on retro-go (`duke3d/main/main.c`), plus these patches to the game, applied into
`build/retro-go/duke3d/chocolate`:

- The ESP32 faults on misaligned 16/32-bit reads: the VOC, LZW, cache, ANM cutscene and WAV header reads are made
  safe (03, 05, 06, 14; the shareware has no cutscenes).
- newlib (08); no keyboard for a save's name: a save is named after its level (04); mono 11 kHz sound with 8
  voices (07); memory: 640 KB left after the art cache (09), and tables sized for 320x200, not 1600x1200 (10).
- Resume: an 11th save slot (`gameR.sav`, loaded at start by `/10`) and a hook in the game's main loop where the
  power-off saves, not while a level loads (11). Auto-sleep, the battery handling and the power-off are Doom's,
  in `duke3d/main/main.c`; the resume save is in `duke3d/port/resume.c`.
- Saves written whole before they replace the old one (12, `duke3d/port/saves.c`, as Doom's patch 16).
- A save's thumbnail taken when the menu hasn't (the power-off's save) (13), and a blank one when the player is
  outside the map (clipping) (17).
- The GRP known by its size, not a CRC of the whole file (02: a 1 MB buffer, and all of a 44 MB GRP read at every
  start); the GRP the launcher picked (15), and the default key bindings whatever `DUKE3D.CFG` says (16).
- `DUKE3D.CFG` written once at a quit from the game's menu (18: the second write used freed memory, a crash).
- Waits sleep between looks instead of keeping a CPU core busy: for the skill's sound at a new game (01), on
  screens that wait for a key (19: the shareware's ordering screens, the episode ends), and on the 7 s logo at
  start, which a key now skips (32: no buttons were read there).
- The sound mixer and reverb in `float`, which the ESP32's FPU does (20: `double` was done in software, per
  sample); a sound's start and counts under the mixer's lock (21: a race with the other core could silence a
  looped sound for good).
- Yes/no prompts keep the menu's position (22: their cursor code, a list of no items, set it to 0, or with Up
  held to -1, which no key then answered as Escape; the save menu after "overwrite?"'s No read before its
  names; the soak found it).
- The console ignores a command of only spaces (23: it was compared as a NULL, a crash; the console has no button
  of its own, but the game's key setup menu can bind it to one; the soak found it).
- A recorded demo with no frames is skipped (24: its count is written only when a recording ends with frames still
  buffered, so one cut off by a power-off said 0; the title then loaded its level again and again, reading no
  buttons, until the file was deleted; the soak recorded one).
- Every column of a wall and a wall sprite stays inside its texture (25: only the end columns were kept so; a
  wall sprite seen edge-on stepped thousands of columns past its texture and read megabytes before it, a crash;
  the soak found it).
- A monster pushed outside every sector is put back without reading a sector that isn't there (26: its check
  for a lizard in water read the sector before the first, index -1, before the move was undone; the soak found
  it).
- The mouse setup's digital axes page writes its row names safely (27: it cleared another buffer than the one it
  appended them to, so the names ran past the end of their 512 bytes on the stack; the soak found it).
- The reverb's buffer is freed under the mixer's lock (28: leaving an echo area freed it while the mixer, on the
  other core, could be reading it: a crash).
- No screen-capture file without a capture (29: the save menu wrote 16 KB from a NULL tile when the player was
  outside every sector, a fault on the ESP32; the PC's write just fails).
- Every end of a sound lowers its counts under the mixer's lock (30: the game's own stops ran the callback
  without it, racing the mixer's ends on the other core, as patch 21's starts did).
- The external CON files' version prompts answer yes, the GRP's own CONs (31: they waited for a key on the serial
  port forever; patch 02 had answered the GRP's).
- A cutscene too big for the art cache is skipped (33: the full game's LOGO.ANM is 1.5 MB, the cache ~1.3 MB, so
  it ended the game at start, and VOL41A, VOL43A and VOL4E3 at the fourth episode's start and end; the shareware has
  none). The cache's error report no longer reads a free block's missing handle (a crash in place of its message).
- A player outside every sector (upstream's -1: dead, or killed for it) no longer reads or writes before the sector
  tables (34): the sector checks (exits, secret places, use), the automap's reveal, the weapon's and the screen's
  palettes, a sound's line of sight and underwater pitch, and a moving sector's riders skip it (the CI soak's UBSan at SOAK_SEED=1797860521).

Outside the patches: the music has a lock of its own, so the game's sound calls don't wait for its rendering,
and isn't rendered while paused or silent. The game's 1.9 MB of static arrays go to PSRAM
(`duke3d/components/duke3d/linker.lf`, `duke3d/sdkconfig.defaults`), but not the renderer's: its per-pixel and
per-column variables are in internal RAM and its code (column and span drawers, wall, floor and sky loops, the
sprites' and the sector walk's) in IRAM, as are the sound mixer, the reverb and the music synthesizer (code and
variables, used per sample on the other core), and a frame goes out over SPI while the next one is drawn, once per frame. A button combo's other key, still
held when the combo switched between the game and its menu, is ignored there until released (C+B's C was Enter in
the menu it had just opened). Screens that wait for a key without drawing tell retro-go once a second that the app
is alive (else pressing MENU there showed "App unresponsive", and holding it ended the app).

## OpenTyrian (`opentyrian/patches/`)

The `opentyrian` app (more-games image) is its platform layer (`opentyrian/port/`: a stand-in for the parts of SDL2
the game uses, the frame, the buttons as keys, sound, resume) on the shared ByteBoi platform (`games/common/`:
display, buttons, sound task, power management, from Duke's `main.c`), plus these patches to the game, applied into
`build/retro-go/opentyrian/upstream`:

- The Game Menu's help text is copied a row at a time (01: it copied a byte past each row, past the table at the
  last; the PC test's ASan).
- Saves and settings survive a power cut (02: written to `<name>.tmp`, then put in place; a `.bak` left by a cut is
  put back before reading), as Doom's and Duke's; a file whose writing failed part way leaves the old one.
- The music synthesizer's vibrato on high notes is right (03: at the port's 11 kHz its step overflowed 32 bits;
  the soak's UBSan).
- The music synthesizer works through 128 samples at a time, not 512 (04: its three blocks, 6 KB, were on the
  stack of the sound task, 3 KB, a crash at the first note in esp-emu; the sound is the same).
- A level's start keeps its 64 KB screen copy and 9 KB map buffer off the stack (05: 76 KB at every level's start,
  in a 24 KB main task; the PC's 8 MB stack hid it, the smoke test now checks every function's frame).
- Resume on power-off (06): the game tells the platform where it is (the Game Menu, a level once its start has
  saved, else nothing to keep), and a stored game loads at the next start as the title's Load Game does, once.
  A power-off in the shop's item list saves the game as leaving the list unbought (the highlighted item is worn,
  and the old one's price held in the cash, until a choice: it saved a free item).
- A weapon's next firing position stays within its 8 (07, the soak's UBSan): a bay left at 8 by another weapon
  (special weapons share theirs) stepped to 9, and the shot's damage, speed and graphic were read past their arrays.
- A power-off after a level's end saves the game as the Game Menu does (08): from the end-of-level screen through
  the episode's text to the next Game Menu (it resumed the finished level's start: the level and its cash lost).
  The section saved moves with the level's end (`saveLevel`, which `JE_loadMap` set only later), and the end-of-level
  screen's wait for a key, which draws nothing, stores too.
- The music synthesizer's envelopes and volumes are single precision (09): the ESP32's FPU has no double, and in
  double every sounding operator's every sample went through library calls, too slow beside the display: the music
  broke up and slowed in play (on a device). Its pitch tables stay double (in float the waveforms drift); the
  output matches the double synth's to 79 dB, but for high FM feedback, which is noise by design.

Outside the patches: the game's 0.56 MB of statics go to PSRAM (`opentyrian/components/opentyrian/linker.lf`), its
11 kHz sound goes out at 22 kHz (each sample twice: the DAC's minimum), and a power-off saves only where Tyrian
itself would (it has no save inside a level): in a level the resume is that level's start.

## Celeste (`celeste/patches/`)

The `celeste` app (more-games image) is ccleste's game logic (`celeste.c`) on our platform layer (`celeste/port/`:
the PICO-8 drawing calls on a 128x128 frame, the buttons, sound effects and music, the resume) in place of its
`sdl12main.c`, on the shared ByteBoi platform (`games/common/`). One patch, applied into
`build/retro-go/celeste/upstream`:

- The game says whether it's under way (01: `Celeste_P8_in_game()`, not the title), so a power-off keeps only a game.

Outside the patches: retro-go scales the frame to 240x240 (its filter Off at the first start: nearest neighbour);
the music is upstream's Ogg files converted to raw 16-bit (`celeste/tools/make_data.sh`, on stb_vorbis) and read
from the card ahead of the mixer by a task of its own (games/common's `audio_read` hook: the sound task never
waits for the card, a slow one drops the music out); the resume file holds the game's state, the camera, the
music and the frame as shown, refused from another build (the state holds a pointer).

## Wolfenstein 3D (`wolf3d/patches/`)

The `wolf3d` app (more-games image) is Intenseflow (Fabian Greffrath's Wolf4SDL) on our platform layer
(`wolf3d/port/`: the SDL3 calls it makes, its OPL3 on Doom's DOSBox synth, the buttons, the resume), on the shared
ByteBoi platform (`games/common/`). Applied into `build/retro-go/wolf3d/upstream`:

- The data's directory is an option (01: `--datadir`, searched first).
- The digitized sounds play from the page file in place, stepped at the output rate (02: upstream converted them up
  front to 16-bit stereo, 1.86 MB of the 4 MB of PSRAM for the shareware's).
- Power-safe savegames (03: Doom's patch 16 scheme through `port/saves.c`; every read puts a `.bak` back first;
  a save that can't be written is left out).
- Resume (04): the game kept across a power-off, stored at the top of a frame and loaded before the title.
- Bugs the PC smoke test's sanitizers found: a level start freed the AdLib sound the mixer was playing (05); the PC
  speaker's sounds were read 2 bytes off their data (the struct's padding against the file's layout) and started
  without the audio lock (06); Save Game stayed on after a lost game, and its save (no weapon) drew from a NULL
  picture when loaded (07).
- The signon pictures are const: in flash, not 125 KB of the ESP32's internal RAM (08).
- A power-off with the menu open in a level stores the game too (09: `port_game_loop` in the main menu's wait loop;
  the menu blocks the frame loop and is Wolf's only pause).
- A power-off on the intermission stores the next level's start (10): the game is in progress from the level's end
  to the next level's play, and the intermission's wait for a key ends when a power-off is due (it went off at once,
  without the resume).

Outside the patches: the screen is upstream's 320x200 (`--res 320 200`), sound 22050 Hz; the buttons are key
events (`port/input.c`: C sends Space and Return, C+A the mouse wheel's next weapon, bound at the start when
unbound); the resume file is a savegame behind a version word (the build's and the data set's), refused from another
build or set; the settings are written at a power-off too (upstream writes them at its own Quit), once they were
read (a set that fails its check quits before: its zeros, sound off, would replace them); `--datadir` is the
launcher's file's folder, so a set may sit in a folder of its own.

## Cave Story (`cavestory/patches/`)

The `cavestory` app (more-games image) is NXEngine 1.0.0.6 (Caitlin Shaw's rewrite of Cave Story's engine, imported
as released in `cavestory/upstream`) on our platform layer (`cavestory/port/`: the SDL 1.2 calls it makes, its file
opens, the buttons, the resume), on the shared ByteBoi platform (`games/common/`, its RGB565 frame). Applied into
`build/retro-go/cavestory/upstream`:

- The port's game (01): `main` is called by the port with the data and save folders; no `debug.txt` (every log line
  was a write to the SD card), bitmapped fonts only, no extractor (the data bundle is extracted on a PC), 320x240 at
  the first start, no replay recorded through every game; main.cpp's own `SDL_Delay` hid the port's.
- No stack frame over 16 KB (02): the replay slot search (34 KB) left out, the wavetable's buffer allocated (and
  zeroed: the file is a byte short of the read).
- Bugs the PC smoke test found (03): the script engine read past its command table on text; the drum cache was
  written from a NULL buffer; a skull step on row 0 read row -1; a stage boss had no virtual destructor; a critter
  that can't fly took the flying frame, past its sprite's frames; and, with the ESP32's unsigned `char`, a key list's
  -1 end marker.
- The sound in 4 MB of PSRAM (04; 9.4 MB on the PC before): sound effects stay 8-bit mono, mixed as they play;
  Organya keeps two one-beat buffers (2 s of buffers were 2.8 MB), the next beat made outside the mixer by the
  platform's reader task while the other plays (in the mixer it held the audio lock for a whole beat's synthesis),
  in float, not double;
  songs up to 1024 notes a track; a drum's synthesis stops at its last sample, not one past it.
- The sprite sheets freed at every stage load (05): all of them come to 3 MB.
- Power-safe profiles and settings (06): Doom's patch 16 scheme through `port/saves.c`; a `.bak` is put back before
  a save file is read.
- Resume (07): the game kept across a power-off, stored at the top of a tick and loaded at the next start as the
  title's Load loads a save (where the player was; the stage's enemies as they start); in play, paused, or in the
  inventory or the map (with no script running but the inventory's own).

Outside the patches: the screen is the game's own 320x240, drawn in RGB565 (16-bit surfaces: the sprites keep
their colours); sound 22050 Hz. The buttons are key events (`port/input.c`: C tapped alone the inventory, C with a
direction the weapons and the map, C+B the pause screen, where A, B and C+B resume and its quit, reset and options
keys are left off: NXEngine's options menu can't be reached). Relative paths go to the data folder, `.` and `..` resolved (FatFs has neither: sprites.sif
names `../endpic/pixel.bmp`); the settings, profiles and resume file to `saves/cavestory`. The resume file is a
profile behind a version word (the build's), refused from another build; a stored game loads as a save does: the
player where they were, the stage's enemies back at their start. The settings are the game's own, written as they change.
