# More-games image, plan 4 of 5: Wolfenstein 3D

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Wolfenstein 3D (Wolf4SDL, fabiangreffrath's maintained fork, now named Intenseflow) as a retro-go app,
`wolf3d`, in the more-games image: launcher tab with one entry per data set, shareware and full game from one build,
AdLib music and digitized sounds, ByteBoi buttons, power handling and a resume on power-off, PC smoke test, esp-emu runs.

**Architecture:** As `opentyrian/`: upstream as a pinned submodule (`wolf3d/upstream`), patched by
`wolf3d/patches/*.diff` into the build tree (`wolf3d/tools/patch_wolf3d.sh`). Upstream is C++ on SDL3: our
`wolf3d/port/SDL3/SDL.h` + `port/sdl.c` stand in for the part it uses (8-bit surfaces whose window format is INDEX8,
so `screen`'s pixels are the platform's frame; events from ByteBoi buttons; the audio stream pulled by
`port_audio_mix`; mutexes; no window, renderer, mouse or joystick). Nuked OPL3 is replaced by `port/opl3.h` +
`port/opl3.c` on prboom-go's dbopl (Duke's OPL), found first on the include path (`id_sd.cpp` includes `"opl3.h"`).
Backends: `games/common/` (device) and `wolf3d/tools/pc/pc_platform.c` (Celeste's headless harness).

**Tech Stack:** C++ (gnu++17) and C (gnu17), ESP-IDF 5.4.1 / retro-go, Wolf4SDL at upstream commit
`70fddd21445d38797cabb3997bc02694c81086cf` (https://github.com/fabiangreffrath/wolf4sdl.git, GPLv2 / id licence),
dbopl from `prboom-go/components/prboom`, 7-Zip (host tool: the shareware's ARJ self-extractor), gcc `-m32`
ASan/UBSan, esp-emu.

**Spec:** `docs/superpowers/specs/2026-12-20-more-games-image-design.md`

## Global Constraints

- Upstream never edited; changes are `wolf3d/patches/NN-name.diff`, `patch -p1 -F0` in a scratch tree, copied by
  content. The `src/opl3/` directory is left out of the build (not deleted: just not compiled or on the include path).
- Data: `roms/wolf3d/` holds one or more data sets as shipped (`*.WL1` shareware 1.4, `*.WL6` full game; any
  layout Intenseflow knows, Apogee ones included). Ruling against the spec's "Apogee 1.0-1.2 and Apogee-registered
  1.4 refused": the spec's reason was compile-time layouts; Intenseflow picks the layout at run time
  (`findlayout`), so they play (untested: no data).
- Launcher: the tab lists `vswap.wl1 vswap.wl3 vswap.wl6 vswap.sod vswap.sdm`, whole names (retro-go patch 55 lets
  a tab's extension list hold whole file names, case-insensitive). The app passes `--datadir <dir of the file>
  --game <its extension, lower case>`; started without a file, it passes no `--game` (Intenseflow's priority order).
- Shareware fetch: `http://ftp.gamers.org/pub/games/wolf3d/official/1wolf14.zip`, SHA-256
  `7755d3e6cc8897e9628fa1c13fe24d9657d901af2c3793ae258381431dcc69f2`; `cat WOLF3D1.1 WOLF3D1.2 WOLF3D1.3 > WOLF3D1`,
  `7z x WOLF3D1`; `VSWAP.WL1` SHA-256 `698f217257e2cbb951a4d110ba09140291f38d0121b3784d1d6be59c03a6b47b`.
- Video: `--res 320 200`, the 8-bit frame submitted as is (platform 320x200, as Tyrian's: centred, bars).
- Audio: `--samplerate 22050`, S16 stereo (no repeat). OPL2 music through dbopl at 22050 Hz. Digitized sounds are
  mixed straight from the page file (U8 7042 Hz, resampled in the mixer): upstream's up-front conversion costs
  1.86 MB of PSRAM for the shareware (measured from VSWAP.WL1's sound pages), more for WL6.
- Saves and config: `--configdir RG_BASE_PATH_SAVES "/wolf3d"`. Savegames and the resume file power-safe
  (`port_save_create/commit/recover`, Tyrian's `saves.c`). The config file stays upstream's (a cut resets settings).
- PC builds `-m32 -std=gnu++17` / `gnu17`, ASan/UBSan, `-fstack-usage` (no frame over 16 KB); pass again with
  `-funsigned-char`.
- Partition: `wolf3d` ota_3 after celeste; prboom-go renumbered ota_4, kept last if it fits (plan 5 decides);
  size the build rounded up to 64 KB with room.
- Docs in step: README (tab, SD layout, the shareware zip, the full game's files copied as they are, controls),
  PATCHES.md, DEVELOPMENT.md, CLAUDE.md, web/index.html.

## Controls (decided here)

D-pad: move and turn (arrows). A: fire (Ctrl; also "yes" in prompts, upstream's `ci.button0`). B: strafe (Alt; also
"no"). C (START): use / open (Space; menus select with Space). C+A (SELECT): next weapon: a mouse-wheel-down
event (Intenseflow turns it into the key `KEYD_MWHEELDOWN`); the start hook binds `buttonscan[bt_nextweapon]` to that
key when it is unbound (0). C+B (MENU) tapped: Escape (Wolf's menu, "no"); held 500 ms: retro-go's menu (the
platform's). C+Up (OPTION): retro-go's options. Run: Wolf's own "Always Run" option.

## Review Focus

1. Memory with the full game: VSWAP.WL6 (1.5 MB) loaded whole plus caches must leave room. Pinned in Task 2
   (`heap` step: the harness's live heap after the demo starts under a bound; the up-front conversion fails it).
2. The launcher's file from another data set than the last one played, or a folder with two sets: the chosen set
   plays. Pinned in Task 2 (`two-sets`: `--game wl1` with a decoy incomplete `VSWAP.WL6` beside the WL1 set: the
   shareware plays, no fault).
3. Keys held across a menu into play (C from "New Game" into the level: no stuck use; C held from C+B). Pinned in
   Task 3 (`held-across`, `menu-kept`).
4. A resume file from another data set or build: refused, title. Pinned in Task 3 (`resume-stale`, `resume-other`).
5. Long play: 120 minutes of random buttons. Pinned in Task 3 (soak).

---

### Task 1: Submodule, data, patch script

**Files:**
- Create: `.gitmodules` entry `wolf3d/upstream` at `70fddd2`, `wolf3d/tools/patch_wolf3d.sh` (Celeste's, source
  `$ROOT/upstream/`), `wolf3d/tools/make_data.sh <out dir>` (fetch into `build/wolf3d-dl/` with the SHA-256 check,
  unpack with 7z, check VSWAP.WL1's SHA-256, write `<out>/roms/wolf3d/` with the 8 data files plus `READ1ST.TXT`,
  and `<out>/wolf3d-shareware.zip`)

- [ ] **Step 1:** `wolf3d/tools/make_data.sh build/wolf3d-data`. Expected: FAIL (no script).
- [ ] **Step 2:** Write the scripts.
- [ ] **Step 3:** Run it. Expected: `build/wolf3d-data/roms/wolf3d/` has AUDIOHED, AUDIOT, GAMEMAPS, MAPHEAD,
  VGADICT, VGAGRAPH, VGAHEAD, VSWAP `.WL1`; the zip lists `roms/wolf3d/VSWAP.WL1`; a second run reuses the download.
- [ ] **Step 4:** Commit `wolf3d: upstream submodule, shareware data, patch script`.

### Task 2: Port layer, PC harness to the demo

**Files:**
- Create: `wolf3d/port/port.h` (Celeste's interface: keys, `PORT_WIDTH` 320, `PORT_HEIGHT` 200, `PORT_AUDIO_RATE`
  22050, frame/present/palette/buttons/time/sleep, `port_game_loop`, saves, `port_skip_time`, audio lock/mix,
  resume, `int wolf3d_main(int argc, char **argv)`), `wolf3d/port/SDL3/SDL.h` (C and C++, the names upstream uses),
  `wolf3d/port/sdl.c`, `wolf3d/port/input.c` (Tyrian's with the controls above), `wolf3d/port/opl3.{h,c}`
  (`opl3_chip`, `OPL3_Reset`, `OPL3_WriteRegBuffered`, `OPL3_GenerateStream` on dbopl's `Chip__*`, mono to stereo,
  in 256-sample chunks), `wolf3d/port/saves.c` (Tyrian's), `wolf3d/port/port.cmake`,
  `wolf3d/tools/pc/{CMakeLists.txt,pc_platform.c}` (Celeste's harness; STATE adds `heap`, live bytes from a
  `malloc` wrap), `wolf3d/tools/smoke_test.sh`, `wolf3d/patches/01-datadir.diff` (`--datadir <dir>` searched first:
  FatFs has no `.`, the XDG paths add `/games/wolf3d`), `wolf3d/patches/02-digi-in-place.diff` (`SD_PrepareSound`
  keeps the page pointer and length; `MixDigiChannels` steps a 16.16 position at 7042/22050; nothing freed at
  shutdown; `MixAudio`'s 4 KB buffer static: the sound task has 4 KB)

**Interfaces:** Consumes `games/common/byteboi_game.h`. Produces `port.h`, `wolf3d_main` (argv as upstream's main).

- [ ] **Step 1:** Smoke steps `stack`, `title` (signon, then the title's CRC pinned on first green run),
  `nodata` (an empty data dir: upstream's "No complete ... data files" message, exit non-zero, no sanitizer report),
  `demo` (the attract demo plays: the screen changes over 30 s, music mixed non-zero), `heap` (live heap after the
  demo starts under VSWAP.WL1's size + 1 MB), `two-sets` (Review Focus 2). Run. Expected: FAIL (nothing built).
- [ ] **Step 2:** Implement the port and patch 01 until `stack`..`demo` and `two-sets` pass under ASan/UBSan; `heap`
  FAILS on upstream's conversion (the RED for patch 02).
- [ ] **Step 3:** Patch 02. Expected: all six pass.
- [ ] **Step 4:** Commit `wolf3d: port layer, PC smoke test to the demo`.

### Task 3: Play, saves, resume, cut saves, soak

**Files:**
- Create: `wolf3d/port/resume.cpp` (C++: includes `wl_def.h`; `port_where()` for STATE: map, x, y, angle, health, weapon;
  in progress = `ingame && !demoplayback && playstate == ex_stillplaying` inside `PlayLoop`; store: a header (magic,
  version = FNV-1a of `port_build_id()` xor the data extension's bytes) then `SaveTheGame(file, 0, 0)` into
  `resume.sav`; take: recover, read, remove, check, `LoadTheGame`, `loadedgame = true`, then `GameLoop()`; the
  next-weapon binding), `wolf3d/patches/03-saves.diff` (wl_menu.cpp's savegame writes through `port_save_create/
  commit`, reads after `port_save_recover`), `wolf3d/patches/04-resume.diff` (`port_game_loop()` once a `PlayLoop`
  frame; `port_game_start()` at `DemoLoop`'s start, before `param_tedlevel`), more patches as sanitizers require
- Modify: `wolf3d/tools/smoke_test.sh`

- [ ] **Step 1:** Steps `menu-kept` (C held from C+B: no use in the level), `held-across` (C from the menu's last
  Enter into the level: no door opened), `play` (new game, episode 1, walk and fire: `pos` changes, the pistol's
  sound mixed: the sound CRC differs from the same run without A), `next-weapon` (C+A at E1L1's start, knife and
  pistol held: the weapon field in STATE changes),
  `save-load` (menu save slot 0, walk on, menu load: `pos` back to the saved one), `power` (mid-level power-off; next
  run's first in-game `pos` equals the stored one; a third run shows the title), `resume-stale` (wrong version word:
  title), `resume-other` (a resume stored under `wl1` while `--game` names another set: refused), `cut-bak`/`cut-tmp`
  (on the slot-0 save), `soak` (`SOAK_MINUTES` 120, `SOAK_SEED`), then `UNSIGNED_CHAR=1` with a 10-minute soak.
  Run. Expected: FAIL from `menu-kept` or `power`.
- [ ] **Step 2:** Implement; every sanitizer finding a patch with a header saying why. Expected: PASS, both variants.
- [ ] **Step 3:** Commit `wolf3d: play, saves, resume, soak`.

### Task 4: The app, launcher patch, partition, esp-emu runs

**Files:**
- Create: `wolf3d/CMakeLists.txt`, `wolf3d/main/{CMakeLists.txt,main.c}` (`byteboi_game_t` "Wolfenstein 3D", data
  dir `RG_BASE_PATH_ROMS "/wolf3d"`, check: the launcher file's name, else `VSWAP.WL1`; 320x200; argv from the file;
  resume hooks), `wolf3d/components/wolf3d/{CMakeLists.txt,linker.lf}` (C++ flags; `.bss` to PSRAM; `wl_draw.cpp`'s
  code to IRAM if it links: no device to measure, ruling), `wolf3d/sdkconfig.defaults` (main stack from esp-emu's
  least + 8 KB), `wolf3d/tools/make_launcher_images.py` + `wolf3d/launcher/*.png` (our own art: a brick wall and a
  pistol silhouette, not id's), `patches/55-wolf3d-app.diff` (rg_tool row `'wolf3d': [0, 16, 1048576]`, tab
  `application("Wolfenstein 3D", "wolf3d", "vswap.wl1 vswap.wl3 vswap.wl6 vswap.sod vswap.sdm", "wolf3d", 0);`,
  `scan_folder_cb` also matching whole names: a token with a dot equal to the basename, case-insensitive)
- Modify: `tools/patch_retro_go.sh` (copy `wolf3d/`, its patch script, its PNGs), `partitions-more.csv` (wolf3d
  ota_3, prboom-go ota_4), `tools/emu_test.sh` (`more-wolf3d`: v2.0 SPI, shareware data, milestones `Game data found:
  .*VSWAP\.WL1`, `Game layout: Wolf3d Shareware v1.4`, `Audio: 22050 Hz`, `First frame`; `more-wolf3d-nodata`: v2.6,
  `No game data: .*VSWAP`; `more-launcher` gains `Tab 'wolf3d' added` and one wolf3d entry for the 8 files;
  `more-doom` preps ota 4)

- [ ] **Step 1:** Partition row and emu runs. Run `tools/build.sh`. Expected: FAIL (no app).
- [ ] **Step 2:** Implement until both images build, `nm` shows `wolf3d_main` and `Chip__GenerateBlock2` in
  wolf3d.elf (no `OPL3_Generate` from Nuked), and `tools/emu_test.sh` passes every run.
- [ ] **Step 3:** Commit `wolf3d: the retro-go app, launcher entries, esp-emu runs`.

### Task 5: CI, data bundle, docs

**Files:**
- Modify: `.github/workflows/build.yml` (smoke job: make the data, `wolf3d/tools/smoke_test.sh`; emulator job: the
  wolf3d submodule, `p7zip-full`, the data; release attaches `wolf3d-shareware.zip`), `README.md`, `PATCHES.md`,
  `DEVELOPMENT.md`, `CLAUDE.md`, `web/index.html`

- [ ] **Step 1:** YAML check as plan 3's Task 5; `web/build.sh` into a scratch dir.
- [ ] **Step 2:** Commit `wolf3d: CI, release data bundle, docs`.
