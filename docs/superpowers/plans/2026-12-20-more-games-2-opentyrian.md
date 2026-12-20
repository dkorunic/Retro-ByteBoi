# More-games image, plan 2 of 5: OpenTyrian

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** OpenTyrian (Tyrian 2.1 freeware) as a retro-go app, `opentyrian`, in the more-games image: launcher tab,
sound and AdLib music, ByteBoi buttons, power handling and a resume on power-off, PC smoke test and esp-emu run.

**Architecture:** As `duke3d/`: upstream OpenTyrian as a pinned submodule, patched by `opentyrian/patches/*.diff`
into the build tree; our `port/` replaces its SDL platform files (`video.c`, the scalers, `joystick.c`, the SDL
calls in `loudness.c` and `keyboard.c` through a small `port/SDL.h` subset) on a `port.h` with two backends. The
ByteBoi backend is a new shared component, `games/common/` (Duke's `main/main.c` platform code, generalised only
where OpenTyrian differs); the PC backend, `opentyrian/tools/pc/pc_platform.c`, as Duke's. Duke and Doom are not
touched.

**Tech Stack:** C (gnu17), ESP-IDF 5.4.1 / retro-go, OpenTyrian (GPLv2+) at upstream commit
`26e40a2012903812f16aae5dd6af2be50b96b5cb`, its DOSBox OPL emulator (LGPL 2.1+), gcc `-m32` ASan/UBSan, esp-emu.

**Spec:** `docs/superpowers/specs/2026-12-20-more-games-image-design.md`

## Global Constraints

- Upstream is a submodule (`opentyrian/upstream`), never edited; changes are `opentyrian/patches/NN-name.diff`
  applied with `patch -p1 -F0` by `opentyrian/tools/patch_opentyrian.sh` in a scratch tree, copied by content.
- 320x200 8-bit indexed frame, centred on the 320x240 panel (20-row black bars), palette as the game sets it.
- Audio: OpenTyrian's mixer at `11025 * OUTPUT_QUALITY` with `OUTPUT_QUALITY` 2 (22050 Hz, over the DAC's ~19.5 kHz
  minimum), mono S16 duplicated to the stereo `port_audio_mix` buffer; its own OPL emulator (`opl.c`), not
  Doom's/Duke's dbopl: ruling recorded in the spec's "left to the builder".
- Data: Tyrian 2.1 freeware, lower-case names, in `roms/tyrian/` on the card; fetched from
  `https://camanis.net/tyrian/tyrian21.zip`, SHA-256 pinned in `get_data.sh` (computed on first download in Task 1).
- PC builds `-m32 -std=gnu17 -DRETRO_GO=1`, ASan/UBSan; pass again with `-funsigned-char` (ESP32 `char` is unsigned).
- ESP32 faults on misaligned 16/32-bit accesses: sanitizer `-fsanitize=alignment` findings become patches.
- Partition: `opentyrian` ota_1 in `partitions-more.csv`, prboom-go renumbered ota_2 and kept last (OTA subtypes
  contiguous); size = build rounded up to 64 KB; `tools/build.sh` must still produce both images.
- Docs in step: README (tab, SD layout, controls), PATCHES.md (every patch), DEVELOPMENT.md, CLAUDE.md.

## Controls (decided here; the spec leaves them to the builder)

D-pad: move / menu cursor (arrow scancodes). A: Space (fire; selects in menus). B: Left Ctrl + Left Alt (both
sidekicks). C (START): Return (rear-weapon mode; selects in menus). C+B (MENU): Escape (game menu / back); held
500 ms: retro-go's menu, as Duke. C+Up (OPTION): retro-go's options. C+A (SELECT): unused.

## Review Focus

1. Power cut while `tyrian.sav` is written: the old saves must survive (power-safe scheme). Pinned in Task 3 (cut saves).
2. No data on the card / partial data: the app must say so on screen and return to the launcher, not panic in a loop. Pinned in Task 5 (esp-emu `more-tyrian-nodata`).
3. Keys held across a screen change (menu -> game) must not fire twice or stick. Pinned in Task 2 (`held-across` step).
4. Speed change in retro-go's options (Speed 2x) must not change pitch/rate silently into a broken DAC rate. Pinned in Task 4 (`RG_EVENT_SPEEDUP` sets 1x, as Duke).
5. Long play: no leak or fault over 120 minutes of random buttons. Pinned in Task 3 (soak).

---

### Task 1: Submodule, data fetch, patch script

**Files:**
- Modify: `.gitmodules` (submodule `opentyrian/upstream`, `https://github.com/opentyrian/opentyrian.git`, pinned at
  `26e40a2012903812f16aae5dd6af2be50b96b5cb`)
- Create: `opentyrian/tools/get_data.sh`, `opentyrian/tools/patch_opentyrian.sh`, `opentyrian/patches/` (empty)
- Modify: `.gitignore` (`opentyrian/data/`)

**Interfaces:** Produces `opentyrian/data/` (lower-case Tyrian 2.1 files, `tyrian1.lvl` and `tyrian.exe` among
them) and `sh opentyrian/tools/patch_opentyrian.sh <out dir>` (writes patched upstream `src/` there).

- [ ] **Step 1:** Write `get_data.sh` as `duke3d/tools/get_shareware.sh` (curl to a temp dir, `sha256sum -c`,
  unzip, lower-case flatten as upstream's `get_data.sh`, idempotent). Run it once with a placeholder hash. Expected:
  exit 1, `checksum mismatch` naming the real hash; put that hash in. Run again. Expected: exit 0, `opentyrian/data/tyrian1.lvl` exists.
- [ ] **Step 2:** Write `patch_opentyrian.sh` as `duke3d/tools/patch_duke.sh` (scratch tree, `-p1 -F0`, rsync
  `--checksum`). Run into a scratch dir. Expected: `src/opentyr.c` there, exit 0.
- [ ] **Step 3:** Commit `opentyrian: upstream submodule, data fetch, patch script`.

### Task 2: Port layer and PC smoke test to the title

**Files:**
- Create: `opentyrian/port/port.h` (Duke's `port.h` interface minus GRP/music: keys, `port_framebuffer`,
  `port_present`, `port_set_palette`, `port_buttons`, `port_time_us`, `port_sleep_us`, `port_data_dir`,
  `port_game_loop`, resume, saves, audio start/stop/lock/mix), `opentyrian/port/SDL.h` (types and the subset of
  SDL2 calls the kept upstream files use: surfaces, `SDL_GetTicks`, `SDL_Delay`, `SDL_PollEvent` with key events,
  scancodes and names, `SDL_SwapLE16`, `SDL_strlcpy`, audio-device lock as `port_audio_lock`, joysticks: none),
  `opentyrian/port/sdl.c`, `port/video.c` (replaces `video.c` + `video_scale*.c`: `init_video`, `JE_showVGA`,
  `JE_clr256`, scaler stubs), `port/input.c` (buttons -> SDL key events, Controls above; a key held across a
  `port_buttons` source change is ignored until released, as Duke's), `port/audio.c` (`port_audio_mix` ->
  loudness's callback), `port/paths.c` (relative paths under `port_data_dir()`), `port/port.cmake` (the one source
  list: upstream `src/*.c` minus `video.c`, `video_scale.c`, `video_scale_hqNx.c`, `joystick.c`, `network.c`, plus
  port), `opentyrian/tools/pc/pc_platform.c` (Duke's PC backend: virtual clock, scripted buttons `step:keys:ms`,
  `STATE` lines, frame CRC), `opentyrian/tools/smoke_test.sh`.

**Interfaces:** Produces `port.h` as above and the PC binary `build/opentyrian-pc/opentyrian` with a script
argument; `STATE` lines `STATE t=<ms> screen=<crc32> audio=<nonzero samples>`.

- [ ] **Step 1:** Write `smoke_test.sh` step `title`: run the PC build on `opentyrian/data` with script
  `wait:8000`, then assert the last frame's CRC changed at least 3 times (intro/title animate) and the log has the
  title menu (`STATE` with the menu screen's CRC recorded on first pass and pinned) and `audio=` > 0. Run.
  Expected: FAIL (no binary).
- [ ] **Step 2:** Implement the port files and `pc_platform.c` until the step passes under ASan/UBSan `-m32`.
- [ ] **Step 3:** Add step `held-across`: hold A (Space) from the title into the first menu; assert one selection
  only (the menu screen CRC after the hold is the first submenu's, not the second's). RED, fix if needed, GREEN.
- [ ] **Step 4:** Commit `opentyrian: port layer, PC smoke test to the title`.

### Task 3: PC smoke test: play, save, load, cut saves, soak

**Files:**
- Modify: `opentyrian/tools/smoke_test.sh`, `opentyrian/tools/pc/pc_platform.c`
- Create: `opentyrian/port/saves.c` (Duke's `port/saves.c` scheme), `opentyrian/patches/01-power-safe-saves.diff`
  (config.c's `tyrian.sav`/`tyrian.cfg` writes through `port_save_create`/`port_save_commit`, `port_save_recover`
  before every read), further patches for sanitizer findings (one per cause, named for it)

- [ ] **Step 1:** Steps `play` (new game, episode 1, 60 s of scripted moves and fire: `audio=` rises, frames
  change), `save-load` (finish or skip to the shop, save slot 1, quit, restart, load slot 1: the shop screen's CRC
  matches), `cut-tmp`/`cut-bak` (as Duke's: leave `tyrian.sav.tmp` / only `.bak`; the next start loads the old
  save), `soak` (`SOAK_MINUTES`, default 120, random buttons, `SOAK_SEED` printed; a quit restarts for the time left).
  Run. Expected: `save-load`, `cut-*` FAIL before patch 01.
- [ ] **Step 2:** Patch 01; findings from the steps as patches. Run all steps. Expected: PASS.
- [ ] **Step 3:** Run the whole smoke test again with `-funsigned-char` (`CFLAGS_EXTRA=-funsigned-char`). Expected:
  PASS, the same `STATE` CRCs.
- [ ] **Step 4:** Commit `opentyrian: smoke test (play, saves, cut saves, soak), power-safe saves`.

### Task 4: Shared ByteBoi platform and the app

**Files:**
- Create: `games/common/CMakeLists.txt`, `games/common/byteboi_game.c`, `games/common/byteboi_game.h` (Duke's
  main.c platform: frame + shown surfaces with the copy, palette, battery icon, buttons with the MENU hold,
  power tick/dim/off, auto-sleep option, audio task with the DAC repeat, `RG_EVENT_SHUTDOWN`/`SPEEDUP` handling;
  the game supplies `game_main(int argc, char **argv)`, `game_shutdown(void)`, `game_data_dir`, and resume hooks),
  `opentyrian/CMakeLists.txt`, `opentyrian/main/CMakeLists.txt`, `opentyrian/main/main.c` (the hooks),
  `opentyrian/components/opentyrian/CMakeLists.txt` (port.cmake's list, `-O2`), `.../linker.lf` (libopentyrian.a's
  `.bss`/COMMON to PSRAM as Duke's), `opentyrian/sdkconfig.defaults` (Duke's: PSRAM BSS, main task stack 32 KB to
  start, measured in Task 5), `opentyrian/tools/make_launcher_images.py` + `opentyrian/launcher/*.png` (our own art),
  `patches/53-opentyrian-app.diff` (retro-go: `rg_tool.py` row `'opentyrian': [0, 16, 1048576]`, launcher tab
  `application("Tyrian", "tyrian", "exe", "opentyrian", 0);` after Duke's: the one `tyrian.exe` is the tab's entry)
- Modify: `tools/patch_retro_go.sh` (copy `opentyrian/` as `duke3d/`, run `patch_opentyrian.sh`, `games/common` to
  `build/retro-go/components/byteboi_game`, both apps' launcher PNGs in the images step), `partitions-more.csv`
  (opentyrian ota_1 at 0x90000, prboom-go ota_2 after it)

**Interfaces:** Consumes `port.h` (Task 2). Produces `byteboi_game.h` for plans 3-5:
`void byteboi_game_run(const byteboi_game_t *game)` with `byteboi_game_t { const char *name; const char *data_dir;
int width, height; int (*main)(int argc, char **argv); void (*shutdown)(void); }`.

- [ ] **Step 1:** Run `tools/build.sh`. Expected: FAIL (no opentyrian app) — confirms the table/rg_tool wiring is
  what's missing after adding the partition row.
- [ ] **Step 2:** Implement until `tools/build.sh` writes both images; `xtensa-esp32-elf-nm
  build/retro-go/opentyrian/build/opentyrian.elf | grep -c ' JE_main$'` = 1; the size check passes.
- [ ] **Step 3:** `tools/emu_test.sh`: the main image's runs and more-launcher still pass, and more-launcher logs
  `Tab 'tyrian' added` (add the milestone). Expected: PASS.
- [ ] **Step 4:** Commit `opentyrian: the retro-go app, shared ByteBoi platform component`.

### Task 5: esp-emu runs

**Files:**
- Modify: `tools/emu_test.sh` (header comment; `more-tyrian`: more image, ota 1, v2.6 SDMMC, `roms/tyrian/` with
  the data, milestones `Tyrian data found` and `title` (port logs), stack limits; `more-tyrian-nodata`: no data:
  milestone `no Tyrian data`, `Switching to app launcher`, no panic)
- Modify: `opentyrian/sdkconfig.defaults` (main task stack: measured least + 8 KB margin)

- [ ] **Step 1:** Add both runs. Run. Expected: FAIL until the app logs the milestones and handles missing data.
- [ ] **Step 2:** Make them pass; set the stack from the measured least. Run. Expected: `emulator test passed`.
- [ ] **Step 3:** Commit `emu_test: OpenTyrian in the more-games image`.

### Task 6: Resume on power-off

**Files:**
- Create: `opentyrian/port/resume.c`, `opentyrian/patches/02-resume.diff`
- Modify: `opentyrian/tools/smoke_test.sh` (step `power`: mid-level power-off, next run resumes)

**Interfaces:** `port_game_in_progress()`, `port_resume_store()`, `port_resume_take()` as Duke's. Tyrian saves only
between levels: the resume stores the game as at the current level's start (the engine's "last level" autosave
state) to slot `resume` (`tyrian.sav`'s last-level slot) plus `resume.txt`; the next start loads it once.

- [ ] **Step 1:** Step `power`: play into level 2, power off, restart: the run starts in level 2 (its first frame's
  CRC = the one recorded at that level's start). Run. Expected: FAIL.
- [ ] **Step 2:** Implement. Run the whole smoke test. Expected: PASS.
- [ ] **Step 3:** Commit `opentyrian: resume on power-off`.

### Task 7: CI, data bundle, docs

**Files:**
- Modify: `.github/workflows/build.yml` (smoke job: `opentyrian/tools/get_data.sh && opentyrian/tools/smoke_test.sh`;
  emulator job fetches the data; release attaches `tyrian-data.zip`)
- Create: `opentyrian/tools/make_data.sh` (`tyrian-data.zip`: `roms/tyrian/*` from `opentyrian/data`, ready to unzip
  at the card's root)
- Modify: `README.md`, `PATCHES.md`, `DEVELOPMENT.md`, `CLAUDE.md`, `web/index.html` (the second button's text)

- [ ] **Step 1:** `make_data.sh` into a scratch dir; `unzip -l` lists `roms/tyrian/tyrian1.lvl` and `roms/tyrian/tyrian.exe`.
- [ ] **Step 2:** Workflow and docs. Check: `python3 -c` YAML load shows the new steps and the release `files:`.
- [ ] **Step 3:** Commit `opentyrian: CI, release data bundle, docs`.
