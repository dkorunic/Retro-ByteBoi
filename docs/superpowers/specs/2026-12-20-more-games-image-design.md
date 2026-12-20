# More-games image: design

Date: 2026-12-20. Status: draft for approval.

## Intent

The main image (`build/retro-byteboi.bin`: launcher, retro-core, prboom-go, gwenesis, duke3d) fills the ByteBoi's
4 MB flash. A second whole-flash image, built from this repo next to it, carries more native game ports for people
who would rather have those than the emulators: OpenTyrian, Celeste (Celeste Classic), Wolfenstein 3D, Cave Story, and
Doom if it fits. Users flash one image or the other; both come from the same build, CI run, release and web installer.

## Goals

- `build/retro-byteboi-more.bin`, a whole flash image written at 0x0 like the main one: retro-go's launcher, then
  in priority order **OpenTyrian, Celeste, Wolf3D, Cave Story** (required), then **Doom** (if it fits). If flash runs
  out, the lowest priority goes first.
- Each game plays at its original speed on a v2.6 and v2.0 (v1.1 as far as the shared target allows), with sound and
  music, the ByteBoi's buttons, retro-go's menus, the ByteBoi power handling (auto sleep, dim, battery icon, empty
  battery power-off) and a resume save on power-off, as Doom and Duke have.
- The same quality bar as Duke: a headless PC build under ASan/UBSan with a scripted smoke test and soak, an esp-emu
  boot test, sanitizer findings fixed as patches, documented in PATCHES.md / CLAUDE.md / README.md.
- Published like the main image: CI builds and tests both, a `v*` release carries both, the web installer offers
  both.

## Non-goals

- Changing the main image's contents, or refactoring Doom's or Duke's existing code.
- Spear of Destiny, Wolf3D mods, Cave Story mods/translations beyond the standard English freeware, Celeste mods.
- Networking, multiplayer, PC Engine-style emulator additions to this image.
- A device-side installer for game data: data is copied to the SD card by the user.

## Anti-goals (it works but it's a failure if...)

- A game runs visibly slower than the original, or its audio stutters.
- Power-off or a cut save loses progress the other games would have kept (Doom's/Duke's power-safe saves are the bar).
- The main image's games, tests or behaviour change because of this work. (Its launcher gains the hidden new tabs
  and its partition table one rebalance for that: see Image and build.)

## Licensing (decided)

The owner decided to publish everything, binaries and data bundles included, despite two known problems, which the
README must state plainly in a "Licensing" section of the more-games image:

- **Cave Story:** NXEngine is GPLv3; retro-go is GPLv2 (no "or later"). A binary linking both is a licence conflict.
  Cave Story itself is Pixel's freeware.
- **Celeste:** ccleste has no licence; it is a transliteration of Celeste Classic (Maddy Thorson, Noel Berry), whose
  code and assets were never released under a licence permitting redistribution.
- Wolf4SDL (GPL, Carmack's relicensing) and OpenTyrian (GPLv2+) are fine; Wolf3D shareware and Tyrian 2.1 freeware
  data are freely distributable.

Do not re-raise this decision; keep the README note accurate.

## Constraints

- 4 MB flash, 64 KB below 0x10000 (bootloader, partition table, NVS, otadata). Launcher 448 KB and prboom-go 851 KB
  (today's partitions) are known; roughly 2.7 MB for the new games with Doom, 3.5 MB without. App partitions are
  64 KB aligned; `tools/build.sh` must keep failing when an app outgrows its partition.
- 4 MB PSRAM, ~300 KB internal heap before the app; IRAM is small (retro-core and Duke are near full).
- ESP32 faults on misaligned 16/32-bit accesses; `char` is unsigned (PC tests: also run with `-funsigned-char`).
- Display 320x240 RGB565 over SPI (~31 ms a full frame); DAC audio needs >= ~19.5 kHz output.
- retro-go is a pinned, never-edited submodule; changes go through `patches/*.diff`. Upstream game sources likewise
  are pinned submodules, changed only by each game's `patches/*.diff`.

## Approaches considered

1. **Second image in this repo (chosen).** Same build, patches, target, CI, release and web installer; a second
   partition table; each game an app directory like `duke3d/`. One launcher binary and one prboom-go binary serve
   both images: ESP32 apps run from any partition (MMU-mapped), and the launcher already hides tabs whose partition
   is missing (`rg_system_have_app`).
2. Separate repo using this one as a submodule: duplicates build/CI/installer glue; Doom's patches would drift.
3. One image with games chosen at install time: retro-go switches apps by fixed partition slots/otadata; messy.

## Design

### Image and build

- `partitions-more.csv` next to `partitions.csv`: launcher (ota_0), opentyrian, celeste, wolf3d, cavestory,
  prboom-go (if it fits). Partition sizes are set from measured builds, rounded up to 64 KB, spare to the last, as
  the main table is. Subtypes per app, launcher ota_0 (blank otadata starts it).
- `tools/build.sh` builds the union of both tables' apps with one `rg_tool.py` run, then merges two images:
  `build/retro-byteboi.bin` (unchanged) and `build/retro-byteboi-more.bin`, each with its own partition table,
  checking every app against its partition in each table.
- New apps are registered with retro-go like Duke (patch 23's pattern: `rg_tool.py`'s app table, a launcher tab in
  `applications.c`, tab images appended by `tools/patch_retro_go.sh`, own art made by a script as Duke's
  `make_launcher_images.py`). The launcher is the same binary in both images.
- *Builder's-check call:* the launcher has 4 KB of room left (454,624 bytes in 0x70000); the new tabs won't fit.
  The main table gives the launcher 64 KB more, taken from gwenesis's ~130 KB of room (shift gwenesis's start; the
  main image is always written whole, as commit 53d40dc's rebalance was). Not two launcher builds: one binary,
  less build glue.
- Launcher tabs list one entry per playable data set, not every data file (Wolf3D has ~9 files per version). How is
  the builder's call (e.g. a launcher patch matching `VSWAP.*` only, or an entry for apps without files).

### Per-game layout (as `duke3d/`)

`<game>/` with: the upstream as a pinned submodule (outside `build/`), `patches/*.diff` applied by a
`tools/patch_<game>.sh` into a scratch tree and copied by content, `port/` (our platform layer on a `port.h` with
two backends: `main/main.c` on retro-go, `tools/pc/pc_platform.c` headless), `launcher/` art, `tools/` (data fetch
with SHA-256 check, smoke test, demo GIF), `sdkconfig.defaults`, a linker fragment for IRAM/DRAM placement where
measured hot.

The power code new apps need (dim/fade, auto sleep from `NS_APP` "AutoSleep", battery icon on the sent frame,
`power_off`, power-safe `.tmp`/`.bak` saves, resume record) is today duplicated in prboom-go's and Duke's main.c.
The new games share one copy in a small common component (`games/common/`, taken from Duke's main.c and
`port/saves.c`/`resume.c`); Doom and Duke stay as they are (non-goal).

### Wolfenstein 3D (`wolf3d/`)

- Upstream: Wolf4SDL (fabiangreffrath's maintained fork); jkirsons' 2018 ESP32 port as reference only.
- Data: shareware 1.4 (`*.WL1`, fetched for tests) and the full game 1.4 as sold today (Activision/GT/Steam
  `*.WL6`, Wolf4SDL's `GOODTIMES`), in `roms/wolf3d/`. Wolf4SDL picks the data version at compile time; one build
  plays both (run-time selection by the file the launcher passes, via a patch), as Duke takes the launcher's GRP.
  *Builder's-check call:* Apogee 1.0-1.2 and Apogee-registered 1.4 `.WL6` are refused with a message (other
  layouts, no test data).
- Video: 320x200 centred, 20-row black bars. Music: AdLib through the OPL synth Doom and Duke already use; PC
  speaker/digitized sounds through the mixer. 70 Hz game logic as the original.

### Celeste (`celeste/`)

- Upstream: ccleste (lemon32767, archived). Its platform file is replaced by our port.
- Video: 128x128 scaled to 240x240 by nearest neighbour (a precomputed 128->240 index table), centred, black bars
  left and right. 30 FPS fixed, as PICO-8.
- Audio: the sound effects are WAVs; the music is Ogg. Our tool converts both to raw PCM at the output rate for the
  SD card (`roms/celeste/`), streamed by the audio task; no Ogg decoder on the device.
- Data: the converted bundle is a release asset (`celeste-data.zip`, see Data bundles), built by
  `celeste/tools/make_data.sh` from the submodule's `data/` (ffmpeg in CI).
- Saves: ccleste has no save; the resume save on power-off stores the room/state it can (its `Celeste_P8_save_state`
  API) plus deaths/time.

### Cave Story (`cavestory/`)

- Upstream: original NXEngine (Caitlin Shaw, 1.0.0.6 era, C++/SDL1, 320x240 native), not nxengine-evo (bigger,
  C++11/SDL2, widescreen). Its SDL usage is replaced by our port (a minimal SDL 1.2 surface subset, as Duke's
  `port/SDL.h` stands in).
- Data: the freeware English Cave Story (Aeon Genesis translation, `Doukutsu.exe` 1.0.0.6 + `data/`), in
  `roms/cavestory/`. *Builder's-check call:* NXEngine's extraction from `Doukutsu.exe` runs on the PC
  (`cavestory/tools/make_data.sh`, the PC build's extractor), not on the device: the bundle is the extracted files;
  the device build leaves the extractor out. Fetch script with SHA-256 for tests.
- Video: 320x240 native, full screen. 50 FPS logic as the original. Music: its Organya synth; sound effects from its
  `.pxt` generator.
- Saves: the game's own `profile.dat` through the power-safe save scheme; resume save on power-off.
- Risks to measure first: code size (C++ runtime, exceptions/RTTI off if the code allows), PSRAM use of sprite
  sheets (keep them 8-bit indexed if RGB565 doesn't fit), full-screen blit speed from PSRAM.

### Doom

The existing prboom-go app and binary unchanged, its partition in the new table if the measured total fits.

### OpenTyrian (`opentyrian/`)

Upstream OpenTyrian; jkirsons' ESP32 port as reference. Tyrian 2.1 freeware data in `roms/tyrian/`. 320x200 centred,
20-row bars. Music: its OPL (AdLib) player, through the OPL synth Doom/Duke use if it fits theirs, else its own.
Saves: its own save slots through the power-safe scheme; resume save on power-off.

### Testing

Per game, as Duke: PC smoke test (ASan/UBSan, `-m32 -std=gnu17`/`gnu++17`, scripted buttons, title, play, save,
load, power-off + resume, cut saves, sound and music running, 120 min soak with random buttons), also passing with
`-funsigned-char`; `tools/emu_test.sh` boots the more-games image in esp-emu and starts each game (milestones,
`MIN_STACK`/`MIN_TASK_STACK`, no `E (` lines). Device tests by the owner (performance numbers come only from there).

### Data bundles

*Builder's-check call*, following the decision to publish everything: each release carries a ready-to-unzip SD
layout per game whose data is free to download: `celeste-data.zip`, `wolf3d-shareware.zip`, `cavestory-data.zip`
(extracted), `tyrian-data.zip`. Each made by the game's `tools/make_data.sh` from the
checksummed download. The full Wolf3D is bought by the user and copied as is. README's SD sections say "unzip
this to the card's root".

### CI, release, installer, docs

- CI: smoke tests for each game (data fetched with checksums), firmware job builds both images, emulator job tests
  both, release attaches `retro-byteboi.bin`, `retro-byteboi-more.bin` and the data bundles.
- Web installer: two choices (two manifests), each the whole image at 0x0.
- README: the more-games image (contents, SD layout per game, controls, the Licensing section above); DEVELOPMENT.md
  (building, testing); PATCHES.md (every new patch); CLAUDE.md (architecture notes as for Duke).

### Order of work

1. Image plumbing: `partitions-more.csv` with launcher + Doom, build/CI/release/installer for two images, launcher
   tab mechanism for the new apps.
2. OpenTyrian. 3. Celeste. 4. Wolf3D. 5. Cave Story. 6. Size check: Doom stays if it fits.

## Left to the builder

Controls per game (within the ByteBoi's buttons and the existing C-combo virtual keys; documented in README), the
launcher-entry mechanism, partition sizes, which functions go to IRAM (measured), sample rates and mixer details,
how the common power component is cut, the exact resume state per game, and PC test scripts' contents.
