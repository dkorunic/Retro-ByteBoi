# More-games image, plan 1 of 5: image plumbing

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `tools/build.sh` writes a second whole-flash image, `build/retro-byteboi-more.bin` (launcher + Doom for now),
tested in esp-emu, released by CI and offered by the web installer next to the main image.

**Architecture:** A second partition table, `partitions-more.csv`. `tools/build.sh` builds the union of both tables'
apps once and merges one image per table; apps are the same binaries in both (an ESP32 app runs from any partition).
The main table gives the launcher 64 KB from gwenesis's room first, for the game tabs plans 2-5 add.

**Tech Stack:** POSIX sh, ESP-IDF 5.4.1 (`gen_esp32part.py`, esptool `merge_bin`), esp-emu 1.5.0, GitHub Actions,
ESP Web Tools 10.4.0.

**Spec:** `docs/superpowers/specs/2026-12-20-more-games-image-design.md`

Later plans, one per game, written when reached (each needs its upstream read first): 2 OpenTyrian, 3 Celeste,
4 Wolf3D, 5 Cave Story (+ the Doom size check).

## Global Constraints

- 4 MB flash; app partitions 64 KB aligned; `tools/build.sh` fails when an app outgrows its partition (esptool doesn't check).
- The launcher is ota_0 in both tables (blank otadata starts it); the whole image is written at 0x0, also for updates.
- The main image's apps, tests and behaviour don't change; only the launcher partition grows (0x70000 -> 0x80000)
  and the following partitions shift.
- Shell scripts stay POSIX sh, as the existing ones; no new dependencies in the CI containers.
- Docs in step: README.md, DEVELOPMENT.md, CLAUDE.md (partitions, build outputs, CI).

## Review Focus

1. A card used with the main image (boot.json naming `duke3d`, retro-core's systems) booted with the more-games
   image: the launcher must come up without a panic or a switch loop. Pinned in Task 3 (`more-launcher` run).
2. An app over its partition in either table: the build must fail naming the table. Pinned in Task 2 Step 2.
3. The web installer serving the wrong file for a choice (both are whole images: a mix-up flashes the other image,
   no brick). Pinned in Task 4 Step 2 (manifest check).
4. The main image after the rebalance: Doom and Duke still boot at their new offsets. Pinned in Task 1 (emu test).
5. Release assets: both images attached with distinct names. Pinned in Task 4 Step 3.

---

### Task 1: Rebalance the main table for a bigger launcher

**Files:**
- Modify: `partitions.csv` (rows and the size comment)
- Modify: `CLAUDE.md` (Apps paragraph: offsets and room)

**Interfaces:** Produces the main table every later plan keeps: launcher 0x10000 size 0x80000; retro-core 0x90000
size 0xb0000; prboom-go 0x140000 size 0xe0000; gwenesis 0x220000 size 0xe0000; duke3d 0x300000 size 0x100000.

- [ ] **Step 1:** Edit the rows to the values above (subtypes unchanged) and the comment's sizes (launcher 512 KB,
  gwenesis 896 KB with ~70 KB free: 846,848-byte build).
- [ ] **Step 2:** Run `tools/build.sh` (ESP-IDF shell). Expected: `build/retro-byteboi.bin`, no size error.
- [ ] **Step 3:** Run `tools/emu_test.sh`. Expected: `emulator test passed` (doom at ota 2, duke3d at ota 4 as before).
- [ ] **Step 4:** Commit `partitions: 64 KB more for the launcher, from gwenesis`.

### Task 2: Second table and two images from one build

**Files:**
- Create: `partitions-more.csv`
- Modify: `tools/build.sh`

**Interfaces:** Produces `build/retro-byteboi-more.bin` and the table later plans add rows to: launcher ota_0
0x10000 size 0x80000; prboom-go ota_5 0x90000 size 0xe0000 (Doom goes last; games take ota_1-ota_4 in priority
order: opentyrian, celeste, wolf3d, cavestory).

- [ ] **Step 1:** Write `partitions-more.csv` with the main table's nvs/otadata/phy_init rows, the two app rows above,
  and a header comment as `partitions.csv`'s (what it is, the priority order, sizes measured, Doom only if it fits).
- [ ] **Step 2:** Change `tools/build.sh`: `APPS` = the union (first-seen order) of both tables' app rows; one
  `rg_tool.py ... build $APPS`; then for each pair `partitions.csv retro-byteboi.bin`, `partitions-more.csv
  retro-byteboi-more.bin`: `gen_esp32part.py` to `build/<image>.partitions.bin`, the size check (its error names the
  table: `"$bin: N bytes, partition M in partitions-more.csv"`), `merge_bin` to `build/<image>`; final lines name
  both images. The sdkconfig-staleness loop runs over `$APPS`.
- [ ] **Step 3:** Run `tools/build.sh`. Expected: both images written; `python3 $IDF_PATH/components/partition_table/gen_esp32part.py build/retro-byteboi-more.partitions.bin` lists launcher and prboom-go only.
- [ ] **Step 4:** Check the size failure: temporarily set prboom-go's size in `partitions-more.csv` to 0x10000, run
  `tools/build.sh`. Expected: exit 1 with `prboom-go/build/prboom-go.bin: 850800 bytes, partition 65536 in
  partitions-more.csv`. Restore it.
- [ ] **Step 5:** Commit `build: a second image, retro-byteboi-more.bin (launcher, Doom)`.

### Task 3: esp-emu covers the second image

**Files:**
- Modify: `tools/emu_test.sh`

**Interfaces:** Consumes `build/retro-byteboi-more.bin`. Produces `prep <name> <image> <ota> <rev> <app> <file>`
(an image argument added); runs named `more-*`, which plans 2-5 extend with one run per game.

- [ ] **Step 1:** Add the image argument to `prep` (existing calls pass `$IMAGE`), `MORE_IMAGE="$ROOT/build/retro-byteboi-more.bin"` to the files checked at start, and two runs:
  - `more-launcher`: more image, blank otadata (`-`), revision 2 (v2.6, SDMMC), SD with
    `retro-go/config/boot.json` naming `duke3d` (`{"BootName":"duke3d","BootArgs":"/sd/roms/duke3d/DUKE3D.GRP","BootFlags":0}`; prep's `<app>`/`<file>` empty, the JSON written after prep).
    Milestones `using SDMMC`, `Storage mounted`, `Tab 'doom' added`; also fail if the log has `Tab 'duke3d' added`
    or `Switching to app` (the launcher must stay up).
  - `more-doom`: more image, ota 5, revision 1 (v2.0, SPI), Freedoom 1; milestones `using SDSPI`, `IWAD found`, `G_DoPlayDemo`.
- [ ] **Step 2:** Run `tools/emu_test.sh`. Expected: `ok` for launcher, doom, duke3d, more-launcher, more-doom;
  `emulator test passed`.
- [ ] **Step 3:** Update the script's header comment (five runs, what each covers). Commit
  `emu_test: the more-games image (launcher with a main-image card, Doom)`.

### Task 4: CI, release and the web installer

**Files:**
- Modify: `.github/workflows/build.yml`
- Modify: `web/build.sh`, `web/index.html`, `web/manifest.json`
- Create: `web/manifest-more.json`

**Interfaces:** Consumes both images. Produces `web/build.sh <out dir> <retro-byteboi.bin> <retro-byteboi-more.bin> <version>`.

- [ ] **Step 1:** Workflow: firmware job copies both images into the artifact (`path:` both); release `files:` both;
  pages calls `web/build.sh site firmware/retro-byteboi.bin firmware/retro-byteboi-more.bin "$VERSION"`. The
  emulator job is unchanged (Task 3's runs are in `emu_test.sh`).
- [ ] **Step 2:** `web/build.sh`: the new argument, the 0xE9-at-0x1000 check on each image, `manifest-more.json`
  written with the version like `manifest.json`, the more image copied as `retro-byteboi-more.bin`. Check: run it
  into an empty scratch dir with both images; `python3 -c` asserts each manifest's only part `path` is its own
  image's file name and exists in the dir.
- [ ] **Step 3:** `web/index.html`: a second `esp-web-install-button manifest="manifest-more.json"` with a short
  heading ("More games: launcher with Doom; OpenTyrian, Celeste, Wolf3D and Cave Story to come"), the main
  button's text says which image it installs. `manifest-more.json`'s `name` says the same. Release check: a dry
  read of the workflow shows `files:` naming both images.
- [ ] **Step 4:** Commit `ci, web: build, release and install both images`.

### Task 5: Documentation

**Files:**
- Modify: `README.md`, `DEVELOPMENT.md`, `CLAUDE.md`

- [ ] **Step 1:** README: a "More-games image" section (what it holds now and what's coming, flashing is the same
  command with `retro-byteboi-more.bin`, a card works with both, the installer's two choices). DEVELOPMENT.md:
  `tools/build.sh` writes both images; emu test's new runs. CLAUDE.md: the second table and image in the Commands
  block, the Apps paragraph and the CI section.
- [ ] **Step 2:** Commit `docs: the more-games image`.
