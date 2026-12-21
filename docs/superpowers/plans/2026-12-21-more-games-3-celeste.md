# More-games image, plan 3 of 5: Celeste

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Celeste Classic (ccleste, the C port of the PICO-8 game) as a retro-go app, `celeste`, in the more-games
image: launcher tab, its sound effects and music, ByteBoi buttons, power handling and a resume on power-off, PC smoke
test and esp-emu runs.

**Architecture:** As `opentyrian/`: ccleste as a pinned submodule (`celeste/upstream`), patched by
`celeste/patches/*.diff` into the build tree (none known yet: sanitizer findings become patches). Its platform file
(`sdl12main.c`) is replaced by our `celeste/port/` on a `port.h` with two backends: the shared ByteBoi platform
`games/common/` (plan 2) and a headless PC harness (`celeste/tools/pc/pc_platform.c`, Tyrian's). No SDL stand-in:
the port implements ccleste's PICO-8 callbacks (`Celeste_P8_set_call_func`) directly on a 128x128 8-bit frame.

**Tech Stack:** C (gnu17), ESP-IDF 5.4.1 / retro-go, ccleste at upstream commit
`261d96f15af430b8111abc7a5250229246654f52` (no licence: decided, README notes it), stb_vorbis (public domain,
host tool only) for the music's conversion, gcc `-m32` ASan/UBSan, esp-emu.

**Spec:** `docs/superpowers/specs/2026-12-20-more-games-image-design.md`

## Global Constraints

- Upstream is a submodule (`celeste/upstream`, https://github.com/lemon32767/ccleste.git), never edited; changes are
  `celeste/patches/NN-name.diff`, `patch -p1 -F0` in a scratch tree, copied by content (`celeste/tools/patch_celeste.sh`).
- Video: 128x128, 16 colours (PICO-8's palette, `pal()` remaps), submitted as is; retro-go scales it to 240x240
  centred (Scaling "Fit"), nearest neighbour: the app sets its display filter to Off at its first start only
  (`rg_display_set_filter(RG_DISPLAY_FILTER_OFF)` when `NS_APP` "DispFilter" was never stored), so the player's later
  choice stays. Ruling against the spec's "precomputed 128->240 index table": retro-go's scaler is that table.
- 30 FPS fixed (PICO-8's): update, draw, present, then sleep to the next 1/30 s.
- Audio at 22050 Hz (the data's rate, over the DAC's minimum: no repeat), mono S16 duplicated to stereo. Sound
  effects: upstream's 23 `snd*.wav` (22050 Hz mono S16) read into PSRAM at start, mixed on 8 channels (SDL_mixer's
  default). Music: `mus*.pcm`, raw S16LE 22050 Hz mono converted from upstream's `mus*.ogg`, streamed from the card by
  the sound task (a 2 KB read at a time), looped, with `music(index, fade_ms)`'s fade in and out. No Ogg decoder on
  the device (spec).
- Data on the card: `roms/celeste/`: `gfx.bmp`, `font.bmp` (read at start, 4-bit and 1-bit BMPs), the WAVs, the PCMs,
  and `celeste.p8`, an entry file for the launcher's tab (one line of text). Made by `celeste/tools/make_data.sh
  <out dir>` (writes `<out>/roms/celeste/` and `<out>/celeste-data.zip`): the converter is built from stb_vorbis
  fetched at a pinned commit, SHA-256 checked, into `build/` (ruling against the spec's "ffmpeg in CI": no ffmpeg on
  the development machine, and one tool for CI and PC).
- PC builds `-m32 -std=gnu17`, ASan/UBSan, `-fstack-usage` (no frame over 16 KB); pass again with `-funsigned-char`.
- Partition: `celeste` ota_2 in `partitions-more.csv` after opentyrian; prboom-go renumbered ota_3, kept last; size
  the build rounded up to 64 KB with room. Both images still build; the emu suite stays green.
- Docs in step: README (tab, SD layout, controls, the licensing note: ccleste has no licence; Celeste Classic is
  Maddy Thorson's and Noel Berry's), PATCHES.md, DEVELOPMENT.md, CLAUDE.md.

## Controls (decided here)

D-pad: move (PICO-8 left/right/up/down). A: jump (PICO-8 Z). B: dash (PICO-8 X). C (START): pause (ccleste's own
pause; the title starts with jump, as PICO-8). C+B (MENU) held 500 ms: retro-go's menu (the platform's); tapped:
nothing. C+Up (OPTION): retro-go's options. C+A (SELECT): unused.

## Review Focus

1. The card read stalls (a slow card, the game saving): the music must keep playing or drop out quietly, never block
   the game or glitch into noise. Pinned in Task 2: the PC harness delays every music read by a scripted amount
   (`slowsd:N`), the mixed audio must stay non-zero and the frame count unchanged.
2. A data folder with missing pieces (a WAV or a PCM gone): the game runs without that sound, says so in the log,
   never faults. Pinned in Task 2 (`partial-data` step: one WAV and one PCM removed).
3. Keys held across the title into the game, and across retro-go's menu: one jump, no stuck dash. Pinned in Task 3
   (`held-across`).
4. A resume state from another data or build version (a stale `resume.sav`): refused by its size and a version
   word, the game starts at the title. Pinned in Task 3 (`resume-stale`).
5. Long play: 120 minutes of random buttons, no leak or fault. Pinned in Task 3 (soak).

---

### Task 1: Submodule, data, patch script

**Files:**
- Create: `.gitmodules` entry `celeste/upstream` at `261d96f15af430b8111abc7a5250229246654f52`,
  `celeste/tools/patch_celeste.sh` (Tyrian's, source `$ROOT/upstream/`), `celeste/tools/make_data.sh`,
  `celeste/tools/ogg2pcm.c` (stb_vorbis_decode_filename -> raw S16LE; refuses a file not 22050 Hz mono)
- Modify: `.gitignore` (none: data is generated under `build/`)

- [ ] **Step 1:** `celeste/tools/make_data.sh build/celeste-data`. Expected: FAIL (no script).
- [ ] **Step 2:** Write the scripts: stb_vorbis.c from `https://raw.githubusercontent.com/nothings/stb/<commit>/stb_vorbis.c`
  (pin the commit and its SHA-256 on first download, trust-on-first-use, ledger it) into `build/stb/`, `ogg2pcm`
  built with the host `cc -O2`, the five `mus*.ogg` converted, files copied, `celeste.p8` written, the zip made.
- [ ] **Step 3:** Run it. Expected: `build/celeste-data/roms/celeste/` with 23 WAVs, 5 PCMs (sizes = durations x
  44100 bytes: mus0 46.7 s, mus10 38.2 s, mus20 59.5 s, mus30 29.7 s, mus40 8.5 s, within 1%), 2 BMPs, `celeste.p8`;
  `unzip -l build/celeste-data/celeste-data.zip` lists `roms/celeste/mus20.pcm`.
- [ ] **Step 4:** Commit `celeste: upstream submodule, data conversion, patch script`.

### Task 2: Port layer, PC harness to the title, sound

**Files:**
- Create: `celeste/port/port.h` (Tyrian's interface: keys, `PORT_WIDTH` 128, `PORT_HEIGHT` 128, `PORT_AUDIO_RATE`
  22050, frame/present/palette/buttons/time/sleep, `port_game_loop`, saves, `port_skip_time`, audio lock/mix,
  resume), `celeste/port/platform.c` (the PICO-8 callbacks on the frame: spr, map with its layer mask, print with
  font.bmp, rectfill, circfill, line, pal/pal reset, camera, mget/fget from `tilemap.h`; the BMP reader; the main
  loop `celeste_main(int argc, char **argv)` at 30 FPS; pause), `celeste/port/audio.c` (WAV reader, 8 SFX channels,
  the music stream with loop and fades, `port_audio_mix`), `celeste/port/saves.c` (Tyrian's), `celeste/port/port.cmake`,
  `celeste/tools/pc/{CMakeLists.txt,pc_platform.c}` (Tyrian's harness: virtual clock, scripted buttons, STATE lines,
  `power`, plus `slowsd:N`: each music read waits N ms of the virtual clock), `celeste/tools/smoke_test.sh`

**Interfaces:** Consumes `games/common/byteboi_game.h` names (plan 2). Produces `port.h` and
`int celeste_main(int argc, char **argv)` (argv[1]: the data dir, argv[2]: the save dir).

- [ ] **Step 1:** Smoke test steps `stack`, `title` (the title screen's CRC pinned on first green run, music mixed:
  non-zero samples), `partial-data` (snd1.wav and mus10.pcm removed from a copy: the title shows the same CRC, a
  log line names each missing file, exit 0), `slowsd` (`slowsd:20`: the title's frame count equals the plain run's,
  audio non-zero). Run. Expected: FAIL (nothing built).
- [ ] **Step 2:** Implement until the four steps pass under ASan/UBSan.
- [ ] **Step 3:** Commit `celeste: port layer, PC smoke test to the title`.

### Task 3: Play, resume, cut saves, soak

**Files:**
- Create: `celeste/port/resume.c` (on power-off in a game: `Celeste_P8_save_state` plus the playing music index into
  `resume.sav` with a header: magic, a version word, the state size; through `port_save_create/commit`; the next start
  loads it once, the record emptied first, as Tyrian's), patches as sanitizers require
- Modify: `celeste/tools/smoke_test.sh`

- [ ] **Step 1:** Steps `held-across` (A held from the title into the first room: one jump), `play` (move, jump,
  dash: the screen changes, a dash's sound mixed), `pause` (C: the pause screen, C again: play resumes), `power`
  (mid-room power-off; the next run's first frame CRC equals the frame at the power-off; a third run shows the title),
  `resume-stale` (a `resume.sav` with a wrong version word: the title), `cut-bak`/`cut-tmp` (as Tyrian's, on
  `resume.sav`), `soak` (`SOAK_MINUTES` 120, `SOAK_SEED`), then `UNSIGNED_CHAR=1` with a 10-minute soak. Run.
  Expected: FAIL from `held-across` or `power`.
- [ ] **Step 2:** Implement; every sanitizer finding a patch with a header saying why. Expected: PASS, both variants.
- [ ] **Step 3:** Commit `celeste: play, resume, cut saves, soak`.

### Task 4: The app, partition, esp-emu runs

**Files:**
- Create: `celeste/CMakeLists.txt`, `celeste/main/{CMakeLists.txt,main.c}` (the hooks: `byteboi_game_t` name
  "Celeste", data dir `RG_BASE_PATH_ROMS "/celeste"`, check `gfx.bmp`, 128x128, main, resume hooks; the first-start
  filter default), `celeste/components/celeste/{CMakeLists.txt,linker.lf}`, `celeste/sdkconfig.defaults` (main stack
  from esp-emu's least + 8 KB, as Tyrian's), `celeste/tools/make_launcher_images.py` + `celeste/launcher/*.png`
  (our own art: a mountain and a strawberry, not the game's), `patches/54-celeste-app.diff` (rg_tool row
  `'celeste': [0, 16, 1048576]`, tab `application("Celeste", "celeste", "p8", "celeste", 0);` after Tyrian's)
- Modify: `tools/patch_retro_go.sh` (copy `celeste/` as `opentyrian/`, its patch script, its PNGs),
  `partitions-more.csv` (celeste ota_2 after opentyrian, prboom-go ota_3), `tools/emu_test.sh` (`more-celeste`: v2.0
  SPI, the converted data, milestones `Game data found: .*gfx\.bmp`, `Audio: 22050 Hz`, `First frame`;
  `more-celeste-nodata`: v2.6, `No game data: .*gfx\.bmp`; `more-launcher` gains `Tab 'celeste' added`;
  `more-doom` preps ota 3)

- [ ] **Step 1:** Add the partition row and the emu runs. Run `tools/build.sh`. Expected: FAIL (no app).
- [ ] **Step 2:** Implement until both images build, `nm` shows `Celeste_P8_init` in celeste.elf, and
  `tools/emu_test.sh` passes all runs (stack from the measured least).
- [ ] **Step 3:** Commit `celeste: the retro-go app, esp-emu runs`.

### Task 5: CI, data bundle, docs

**Files:**
- Modify: `.github/workflows/build.yml` (smoke job: `celeste/tools/smoke_test.sh`; emulator job makes the data;
  release attaches `celeste-data.zip` from `celeste/tools/make_data.sh`), `README.md` (the Celeste section, SD
  layout, controls column, licensing note), `PATCHES.md`, `DEVELOPMENT.md`, `CLAUDE.md`, `web/index.html` (the
  second button's text)

- [ ] **Step 1:** YAML check as plan 2's Task 7 (`celeste-data.zip` in the release `files:`, the smoke step present);
  `web/build.sh` into a scratch dir.
- [ ] **Step 2:** Commit `celeste: CI, release data bundle, docs`.
