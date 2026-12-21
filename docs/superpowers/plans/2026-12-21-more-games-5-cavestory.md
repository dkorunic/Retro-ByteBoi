# More-games image, plan 5 of 5: Cave Story, and whether Doom stays

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Cave Story (the original NXEngine 1.0.0.6) as a retro-go app, `cavestory`, in the more-games image: launcher
tab, the freeware English game, Organya music and PixTone sounds, ByteBoi buttons, power handling and a resume on
power-off, PC smoke test, esp-emu runs; then the image's size check: Doom stays only if it fits after Cave Story.

**Architecture:** As `wolf3d/`: upstream unpacked under `cavestory/upstream/`, patched by `cavestory/patches/*.diff`
into the build tree (`cavestory/tools/patch_cavestory.sh`). NXEngine is C++ on SDL 1.2 (+ SDL_ttf, not used at
scale 1): `cavestory/port/SDL/SDL.h` + `port/sdl.c` stand in for the part it uses (16-bit RGB565 surfaces, blits with
colour keys, fill, clip, `SDL_LoadBMP` of 8-bit files, one audio callback pulled by `port_audio_mix`, key events from
ByteBoi buttons, ticks, delay). The screen surface's pixels are the platform's frame (no copy). Backends:
`games/common/` (device; gains RGB565 frames) and `cavestory/tools/pc/pc_platform.c` (Wolf's headless harness).

**Tech Stack:** C++ (gnu++2b, as ESP-IDF 5.4 builds it) and C (gnu17), ESP-IDF 5.4.1 / retro-go, NXEngine 1.0.0.6
(`nx-src-1006.tar.bz2`, GPLv3), gcc `-m32` ASan/UBSan, esp-emu.

**Spec:** `docs/superpowers/specs/2026-12-20-more-games-image-design.md`

## Global Constraints

- Upstream source: `http://nxengine.sourceforge.net/dl/nx-src-1006.tar.bz2`, SHA-256
  `cf9cbf15dfdfdc9936720a714876bb1524afbd2931e3eaa4c89984a40b21ad68` (the Arch AUR package's). No git history of it
  exists (EXL/NXEngine's first commit is already modified). Ruling: unpacked into `cavestory/upstream/` as one import
  commit, untouched, with `cavestory/tools/check_upstream.sh` (download, check the SHA-256, `diff -r` against the
  tree) — a tarball fetched at build time would make every firmware build depend on SourceForge.
- Upstream never edited; changes are `cavestory/patches/NN-name.diff`, `patch -p1 -F0` in a scratch tree, copied by
  content. Left out of every build: `extract/` on the device (the PC's extractor tool only), `nxce/`, `platform/`,
  `tools/`, `graphics/fbdev.cpp`, `graphics/safemode.cpp` on the device (a stand-in prints to the log), the stray
  `.o`/`.obj` files.
- Data: `http://www.cavestory.org/downloads/cavestoryen.zip`, SHA-256
  `aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f` (the Aeon Genesis translation of 1.0.0.6).
  `cavestory/tools/make_data.sh <out>` runs NXEngine's extractor on the PC (its `extract/` + `common/` with a stub
  status printer: `cavestory/tools/extract.cpp`) and writes `<out>/roms/cavestory/`: `data/` (from the zip),
  `org/`, `endpic/`, `wavetable.dat`, `stage.dat` (extracted), `sprites.sif`, `tilekey.dat`, `smalfont.bmp`
  (NXEngine's own files), `sndcache.pcm` (the PixTone sounds rendered once by the PC build: the device would spend
  minutes at its first start), and `Readme.txt`; then `<out>/cavestory-data.zip`. No `Doukutsu.exe` on the card.
- Launcher: tab "Cave Story", `roms/cavestory`, the whole name `stage.dat` (patch 55's whole-name match) its one
  entry.
- Video: 320x240 native, the whole screen, 16-bit (NXEngine's default `screen_bpp`): the platform takes an RGB565
  frame (`byteboi_game_t` gains `pixel_format`; the others stay paletted). 50 FPS game logic as the original
  (`GAME_WAIT` 20 ms on `port_time_us`).
- Audio: NXEngine's 22050 Hz S16 stereo through its own callback; the platform sends it as is (no repeat).
- Memory (4 MB PSRAM): sprite sheets are freed at every stage change (patch: upstream does it only in its 8-bit
  palette mode; all 83 sheets as RGB565 are 6 MB); PixTone sounds kept as rendered (8-bit mono) and mixed in place
  if the `heap` step shows upstream's 16-bit stereo copies over its bound (Wolf's patch 02 pattern).
- Saves: `profile.dat` and `settings.dat` under `RG_BASE_PATH_SAVES "/cavestory"` (a link wrap of NXEngine's relative
  paths, as Duke's `port/paths.c`: data paths go under the data dir, those two under the save dir), `profile.dat`
  power-safe (`port_save_create/commit/recover`). Resume: the game's own profile format in `resume.dat` behind a
  version word (FNV-1a of `port_build_id()`), written at the top of a game tick, read whole, removed, loaded once.
- PC builds `-m32 -std=gnu++2b` / `gnu17`, ASan/UBSan, `-fstack-usage` (no frame over 16 KB); pass again with
  `-funsigned-char`.
- Partition, by the spec's priority (Cave Story required, Doom if it fits): `cavestory` ota_4, its build rounded up
  to 64 KB with room. If it fits in the 640 KB above prboom-go, prboom-go stays (renumbered ota_5); else prboom-go
  leaves the more-games image (its tab hides: the launcher's rule) and Cave Story takes its place.
- Docs in step: README (tab, SD layout, the data zip, controls, the Licensing section's NXEngine GPLv3 note against
  retro-go's GPLv2: already there, kept accurate), PATCHES.md, DEVELOPMENT.md, CLAUDE.md, web/index.html.

## Controls (decided here)

D-pad: move, look up/down, interact (down, as the original). A: jump (Z). B: fire (X). C (START) tapped, released
without another key: inventory (Q). C+Left / C+Right: previous / next weapon (A / S), in `port/input.c` (C held
with a direction: no inventory on its release). C+Down: map system (W). C+A (SELECT): next weapon too (retro-go's
virtual key). C+B (MENU) tapped: Escape (NXEngine's quit/options menu); held 500 ms: retro-go's menu (the
platform's). C+Up (OPTION): retro-go's options.

## Review Focus

1. A stage change after many others: sheets of earlier stages freed, the live heap stays under a bound. Pinned in
   Task 2 (`heap`: STATE's live heap after a walk through five stage changes under 2.5 MB).
2. A tap of C opens the inventory only when no direction joined it; a combination opens nothing. Pinned in Task 3
   (`c-combo`).
3. A resume from another build or a damaged one: refused, title. Pinned in Task 3 (`resume-stale`, `resume-cut`).
4. A cut while the profile saves at a save point: the old profile loads. Pinned in Task 3 (`cut-bak`, `cut-tmp`).
5. Long play: 120 minutes of random buttons, the game's own quit in reach. Pinned in Task 3 (soak).

---

### Task 1: Upstream import, extractor, data

**Files:**
- Create: `cavestory/upstream/` (the tarball's `nx/` tree as is), `cavestory/tools/check_upstream.sh`,
  `cavestory/tools/patch_cavestory.sh` (Wolf's, source `$ROOT/upstream/`), `cavestory/tools/extract.cpp` (calls
  NXEngine's `extract_main` in the zip's folder; `status()`/`safemode::print` to stderr),
  `cavestory/tools/make_data.sh <out dir>` (fetch into `build/cavestory-dl/` with the SHA-256 check, unzip, build
  and run the extractor, copy as in Global Constraints; `sndcache.pcm` comes in Task 2, when the PC build exists)

- [ ] **Step 1:** `cavestory/tools/make_data.sh build/cavestory-data`. Expected: FAIL (no script).
- [ ] **Step 2:** Import (its own commit: `cavestory: NXEngine 1.0.0.6 as released`), write the scripts.
- [ ] **Step 3:** Run both. Expected: `check_upstream.sh` reports the tree identical; `roms/cavestory/` has `data/`,
  `org/` (44 `.org`), `endpic/`, `wavetable.dat`, `stage.dat`, `sprites.sif`, `tilekey.dat`, `smalfont.bmp`; the zip
  lists `roms/cavestory/stage.dat`; a second run reuses the download.
- [ ] **Step 4:** Commit `cavestory: extractor, data, patch script`.

### Task 2: Port layer, PC harness to the title and a stage walk

**Files:**
- Create: `cavestory/port/port.h` (Wolf's interface: `PORT_WIDTH` 320, `PORT_HEIGHT` 240, RGB565 frame,
  `PORT_AUDIO_RATE` 22050, keys, frame/present/buttons/time/sleep, `port_game_loop`, saves, audio lock/mix, resume,
  `int cavestory_main(int argc, char **argv)`), `cavestory/port/SDL/{SDL.h,SDL_ttf.h}`, `cavestory/port/sdl.c`,
  `cavestory/port/input.c` (the controls above), `cavestory/port/paths.c` (the link wraps), `cavestory/port/saves.c`
  (Wolf's), `cavestory/port/port.cmake`, `cavestory/tools/pc/{CMakeLists.txt,pc_platform.c}`,
  `cavestory/tools/smoke_test.sh`, `cavestory/patches/01-*.diff` onward (main renamed `cavestory_main`; no
  extraction on the device; the sheets freed at every stage change)
- Modify: `cavestory/tools/make_data.sh` (render `sndcache.pcm` with the PC build)

**Interfaces:** Consumes `games/common/byteboi_game.h`. Produces `port.h`, `cavestory_main`.

- [ ] **Step 1:** Smoke steps `stack`, `title` (its screen CRC pinned on first green run, Organya music mixed
  non-zero), `nodata` (an empty data dir: a message, exit non-zero, no sanitizer report), `stages` (a new game, the
  start room left through its door into the next; STATE's `stage` changes), `heap` (Review Focus 1: NXEngine's
  stage-select debug (`F2`-less: the harness's `stage:N` step calls `game.switchstage`) through five stages; live
  heap under 2.5 MB). Run. Expected: FAIL (nothing built).
- [ ] **Step 2:** Implement until `stack`..`stages` pass; `heap` FAILS on upstream's kept sheets (the RED for the
  flush patch), unless the sounds' copies already exceed it (then that patch first: its own RED).
- [ ] **Step 3:** The patches. Expected: all five pass; record the heap in the ledger.
- [ ] **Step 4:** Commit `cavestory: port layer, PC smoke test to the stages`.

### Task 3: Play, saves, resume, cut saves, soak

**Files:**
- Create: `cavestory/port/resume.cpp` (`port_where()` for STATE: stage, x, y, health, weapon; in progress = in a
  stage, game mode `GM_NORMAL`, not a script's wait; store at `port_game_loop` (top of `run_tick`, patch): header +
  `profile_save` into `resume.dat`; take: recover, read whole, remove, check, `profile_load` from it, start the game
  there, once), patches as the steps and sanitizers require (`profile_save` through `port_save_create/commit`,
  readers after `port_save_recover`; `port_game_loop`/start hooks)
- Modify: `cavestory/tools/smoke_test.sh`, `cavestory/tools/pc/pc_platform.c` (games/common's 15 s power-off
  fallback and the shutdown's settings write at exit, as Wolf's)

- [ ] **Step 1:** Steps `play` (jump and fire: `y` changes, the fire sound's CRC differs from the run without B),
  `c-combo` (C+Right: next weapon, no inventory; C tapped: the inventory screen), `menu-kept` (C held from C+B: the
  menu's first item not chosen), `save-load` (the first save point's profile written; a new start's Load lands there),
  `cut-bak`/`cut-tmp` (on `profile.dat`), `power` (mid-stage power-off; next run's first in-game `pos` equals the
  stored one; a third run shows the title), `power-menu` (with the Escape menu open: stored too, or a ruling why
  not), `resume-stale` (wrong version word: title), `resume-cut` (the file cut short: refused, title), `soak`
  (`SOAK_MINUTES` 120, `SOAK_SEED`, runs that quit rerun for the time left), then `UNSIGNED_CHAR=1` with a 10-minute
  soak. Run. Expected: FAIL from `play` or `power`.
- [ ] **Step 2:** Implement; every sanitizer finding a patch with a header saying why. Expected: PASS, both variants.
- [ ] **Step 3:** Commit `cavestory: play, saves, resume, soak`.

### Task 4: The app, launcher entry, partitions, esp-emu runs

**Files:**
- Create: `cavestory/CMakeLists.txt`, `cavestory/main/{CMakeLists.txt,main.c}` (`byteboi_game_t` "Cave Story", data
  dir `RG_BASE_PATH_ROMS "/cavestory"`, check `stage.dat`, 320x240 RGB565, resume hooks, settings written at the
  shutdown once read), `cavestory/components/cavestory/{CMakeLists.txt,linker.lf}` (C++ flags, `-fno-exceptions
  -fno-rtti` if the code allows; `.bss` to PSRAM; IRAM only for what a measurement asks for: none without a device),
  `cavestory/sdkconfig.defaults`, `cavestory/tools/make_launcher_images.py` + `cavestory/launcher/*.png` (our own
  art: a cave mouth and a small figure, not Pixel's characters), `patches/56-cavestory-app.diff` (rg_tool row, tab
  `application("Cave Story", "cavestory", "stage.dat", "cavestory", 0);`)
- Modify: `games/common/byteboi_game.{h,c}` (`pixel_format`: RGB565 frames, the battery icon drawn in it),
  `tools/patch_retro_go.sh`, `partitions-more.csv` (the size rule above), `tools/emu_test.sh` (`more-cavestory`: v2.0
  SPI, the data, milestones `Game data found: .*stage\.dat`, `Audio: 22050 Hz`, `First frame`, the title's
  Organya start; `more-cavestory-nodata`: v2.6; `more-launcher` gains `Tab 'cavestory' added`; `more-doom` moved or
  removed with prboom-go)

- [ ] **Step 1:** Partition row and emu runs. Run `tools/build.sh`. Expected: FAIL (no app).
- [ ] **Step 2:** Implement until both images build; record `cavestory.bin`'s size and apply the size rule (a
  ledgered ruling either way, with the numbers); `tools/emu_test.sh` passes every run, Tyrian's, Celeste's and
  Wolf's included (games/common changed).
- [ ] **Step 3:** Commit `cavestory: the retro-go app, launcher entry, esp-emu runs`.

### Task 5: CI, data bundle, docs

**Files:**
- Modify: `.github/workflows/build.yml` (smoke job: `cavestory/tools/smoke_test.sh`; emulator job: the data;
  release attaches `cavestory-data.zip`), `README.md` (Cave Story section, SD layout, controls; the image's list
  without Doom if it left), `PATCHES.md`, `DEVELOPMENT.md`, `CLAUDE.md`, `web/index.html` (the heading's list)

- [ ] **Step 1:** YAML check as plan 4's Task 5; `web/build.sh` into a scratch dir.
- [ ] **Step 2:** Commit `cavestory: CI, release data bundle, docs`.
