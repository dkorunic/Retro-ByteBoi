# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Retro-ByteBoi (formerly ByteBoi-Doom): ESP32 firmware running retro-go's Doom (`prboom-go`, PrBoom 2.5.0) on a CircuitMess ByteBoi,
revisions 1.1, 2.0 and 2.6, from one image, with retro-go's `launcher`, `retro-core` and `gwenesis` alongside (the
apps of retro-go's byteboi-rev1 target). Our patches are Doom's and the shared target's; the emulators are stock. WADs, ROMs and savegames are on the SD card. README.md covers
flashing, the SD layout (WADs; the emulators' ROM folders, BIOS files, Game & Watch's LCD-Game-Shrinker `.gw` files)
and controls. Sibling projects: the CircuitMess sources in `/root/work/src/byteboi/`
(ByteBoi-Library is the hardware reference), and CGB-Bit / Anarch-Bit in `/root/work/src/bit/` (same patterns).

## Commands

```shell
git submodule update --init
. ~/esp/esp-idf/export.sh             # ESP-IDF v5.4.1 builds it; retro-go supports 4.4-5.3 officially
tools/build.sh                        # -> build/retro-byteboi.bin (whole flash image, write at 0x0)
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 build/retro-byteboi.bin
idf.py -C build/retro-go/prboom-go -p /dev/ttyUSB0 monitor
tools/get_freedoom.sh                 # Freedoom 0.13.0 into wads/ (SHA-256 checked); the PC tools need it
tools/smoke_test.sh                   # PC, ASan/UBSan, ~2 min: attract, play/save/load, all maps, resume, demo; both IWADs
tools/smoke_test.sh <iwad> <demo>     # demo mode only: -playdemo that lump to its end (vanilla: exact tic count)
tools/make_demo.sh                    # PC: regenerates demo.gif (Pillow, gifsicle)
web/build.sh <out dir> build/retro-byteboi.bin <version>   # browser installer site (CI does this on v* tags)
```

The smoke test covers the engine and patches, not the device side (display, buttons, SD, audio) or the emulators: a build that
succeeds doesn't show the target settings took effect: check `build/retro-go/prboom-go/sdkconfig` and the ELF's
symbols/strings for what a change is meant to do.

## Architecture

- `retro-go/` is a git submodule (ducalex/retro-go, pinned), never edited in place. `tools/build.sh` rsyncs it to
  `build/retro-go/` (unchanged files keep their times: incremental rebuilds), copies `target/byteboi-2/` into its
  `components/retro-go/targets/`, applies `patches/*.diff` in name order with `patch -F0`, runs
  `rg_tool.py --target byteboi-2 --no-networking build <apps>` (the app rows of `partitions.csv`), `idf.py
  bootloader`, and merges bootloader (0x1000) + `partitions.csv` (0x8000) + each app at its partition's offset with
  esptool, failing when an app outgrows its partition (esptool doesn't check). A patch is made against the
  submodule's files; keep the file's line endings (`prboom-go/main/main.c` is CRLF; edit with `newline=''`).
- `target/byteboi-2/config.h`: retro-go's target macros (`RG_*`). Retro-go configures pins at compile time; the
  2.x revisions differ in the SD interface (2.0: SPI on SPI3, CS GPIO2; 2.6: SDMMC slot 1, 1-bit, fixed pins
  14/15/2) and the shift register's clock/load pins (2.0: 15/0; 2.6: 22/19). v1.1 (ByteBoi-Library Pins2, panel2)
  is 2.0 with its ST7789 turned 180 degrees (LovyanGFX offset_rotation 2: MADCTL MV|MY, `RG_SCREEN_ROTATION` 5),
  charging on GPIO35, an RGB LED on 22/23/19 (driven off in `RG_CUSTOM_PLATFORM_INIT`) and another battery divider
  (library: 0.587 * raw counts + 1694, 3650-4000 mV; through esp_adc_cal's default 11 dB line, 0.8058 mV/count +
  142, that's 0.7285 * pin mV + 1591, an estimate: Doom's battery handling is off on a v1.1, patch 22). Its PSRAM
  is assumed (the v1.x pin maps leave GPIO16/17 free). `byteboi_revision()` (`BYTEBOI_V1_0`/`V1_1`/`V2_0`/`V2_6`,
  defined in rg_system.c by patch 17, read once, first in `platform_init`) follows ByteBoi-Library's `initVer`:
  eFuse BLK3 word 0, bits 0-6, 1 = v2.0, 2 = v2.6 (CircuitOS `HWRevision::get()`: `REG_GET_FIELD(
  EFUSE_BLK3_RDATA0_REG, EFUSE_ADC1_TP_LOW)`), anything else a v1.x: v1.0 if an I2C device acks 0x74 on SDA 23 /
  SCL 22 (bit-banged on GPIO with the internal pull-ups; a line low at idle or a released bit read back low counts
  as no device: v1.1's LED sits on those pins. Not the I2C driver: its IRAM interrupt code overflowed retro-core's
  IRAM, which is full: watch it), else v1.1. v1.0
  (ILI9341 sharing SPI with SD, buttons/backlight/charging on a PCF9539 expander) is refused in every app at
  `rg_system_init`'s end. Pin macros are run-time expressions (fine where retro-go only passes them to
  functions) and `RG_STORAGE_USE_SDMMC()` picks the SD path (patch 02).
- `target/byteboi-2/sdkconfig`: the only `SDKCONFIG_DEFAULTS` (from retro-go's byteboi-rev1). ESP-IDF reads it
  only when it creates the app's `sdkconfig`, so `tools/build.sh` deletes that when the target's is newer;
  check `build/retro-go/prboom-go/sdkconfig` after changing it. PSRAM at 80 MHz (flash at 80 MHz too): the
  ByteBoi's external Lyontek LY68L6400 is 64 Mbit, which needs no SPI host at 80 MHz (a 32 Mbit chip would,
  and v2.0 needs both hosts: LCD on SPI2, SD on SPI3); `SPIRAM_OCCUPY_NO_HOST` makes a 32 Mbit chip abort at
  boot instead. Cache workaround on (chip revision unknown). Our own bootloader (`CONFIG_APP_BUILD_BOOTLOADER=y`).
- Performance: patch 04 moves PrBoom's renderer hot functions (point-filtered column/span drawers, planes, segs,
  BSP, all of `r_things.o`; ~17 KB) to IRAM with an ESP-IDF linker fragment: each ESP32 core's cache serves both
  flash code and PSRAM data, and Doom's textures and zone heap are in PSRAM. Fragments can't name compiler clones
  (`R_DrawVisSprite$isra$0`), hence the whole object. Check placement with `xtensa-esp32-elf-nm` (IRAM is
  0x4008xxxx-0x4009xxxx). retro-go already builds PrBoom with `-O2` (its component's options) and the rest `-Os`;
  keep it so. Not measured on the device yet.
- Apps (`partitions.csv`, 4 MB): launcher ota_0 (what the bootloader starts with otadata blank), retro-core,
  prboom-go, gwenesis; otadata in the gap below 0x10000 (NVS shrunk to 16 KB; unused without networking). Builds
  (release, always: `target/byteboi-2/env.py` wraps rg_tool's `build_app`; info-level logs, `RG_LOGD`/`RG_LOGV`
  compiled out): launcher 440 KB, retro-core 1000 KB, prboom-go 823 KB, gwenesis 976 KB (retro-core's IRAM: ~3 KB left); fmsx (MSX,
  641 KB) would leave no room to grow. retro-go switches apps through otadata and keeps booting the last one
  started, with its file (`retro-go/config/boot.json`), unless the launcher's "Startup" is "Launcher": then games
  start with `RG_BOOT_ONCE`, and `rg_system_init` makes the launcher the next boot (it deletes boot.json, not the
  in-memory values: rewriting them needs `rg_settings_delete` first, or nothing is marked changed). Doom's
  `store_resume` then makes Doom the next boot once more (patch 21). "Quit" goes to `RG_APP_LAUNCHER` (retro-go's
  default, "launcher"). Patch 03's WAD picker is left from when Doom was the only app: now only for a start without a file.
  The target config.h is included by every app (snes9x, nofrendo, ...): no SoC headers in it (`soc/soc.h`'s
  BIT0..BIT31 broke snes9x's `BIT16()`), and `#pragma once` (nofrendo includes `config.h` twice).
- PC tools: `tools/pc_platform.c` is PrBoom's `I_*` layer mirroring `prboom-go/main/main.c` (320x240, palette via
  `V_BuildPalette`, SFX channels with `starttic` as main.c since patch 19, MUS->MIDI->OPL), with `tools/pc_shim/rg_system.h` standing in for retro-go.
  Virtual clock: `I_StartTic` moves it to the next tic once per `gametic` (`D_Display`'s `D_BuildNewTiccmds` calls
  it a second time per pass), `I_uSleep` advances it (wipes wait on `I_GetTime`); hooks `pc_frame`/`pc_tic`,
  input via `pc_key` (`D_PostEvent`). Built `-m32` like the ESP32 (on 64-bit, `rcolumn_t` and friends misalign).
  Also `-std=gnu17` (C23 breaks PrBoom's `void (*)()` thinkers) and `-DRETRO_GO=1` like the firmware: PrBoom's
  logging, `I_Error` (-> `rg_system_panic`: stderr, exit 1) and `.zip` loading go through retro-go, here the shim;
  without it `I_Error` printed to the discarded stdout and aborted. `-timedemo` ends in `I_Error` by design (its
  timing line), so demo mode is `-playdemo`, which exits with `I_SafeExit(0)` at the end marker.
  The engine logs with plain `vprintf` to stdout; tools report on stderr. Sanitizer findings that are real bugs
  become patches (05-09); idioms touching valid memory get per-file exemptions in `smoke_test.sh`, with reasons.
- Power (patch 11, `prboom-go/main/main.c`, after CGB-Bit/Anarch-Bit): `power_tick()` runs in every `I_StartTic`
  (not while retro-go's menus or the WAD picker block): idle for the "Auto sleep" setting (patch 18: Off/1/5/15/
  30 min, default 5, `NS_APP` "AutoSleep") -> `power_off()`, dimmed 10 s before by LEDC fades on retro-go's
  backlight channel 0 (inverted output; `rg_display_set_backlight` would persist the dim value; the ESP32 can't
  stop a fade and a fade's start blocks in the driver until the running one ends, so `power_tick` holds a change
  until `fade_end`, except with a menu key down, patch 20);
  battery from `rg_input_read_battery()` (input task, every 2 s) plus `BYTEBOI_GPIO_CHARGING` (GPIO39, v1.1 GPIO35;
  high = charging, in target config.h): icon below 15%, power-off after 10 s at 0% and at boot; readings under 3 V are
  ignored, and without eFuse ADC calibration (`battery_trusted`) battery handling is off: retro-go's 1100 mV
  default reference is ~±400 mV at the battery, against a 450 mV range. v2.6's battery reference switch (GPIO32;
  v2.0's GPIO32 is SD MOSI) is driven low in `RG_CUSTOM_PLATFORM_INIT` (target config.h). `power_off()` mirrors ByteBoi-Library `shutdown()`
  (backlight/amp held off, no wake source, RTC domains off) then `rg_system_sleep()`; `RG_CUSTOM_PLATFORM_INIT`
  releases the holds in every app (the next boot may be the launcher's; patch 21). `rg_system_sleep` waits at most
  1 s for the keys' release (patch 21; restart and halt still wait forever: a key held at a reset starts recovery
  mode, `RG_RECOVERY_BTN` is any key). Resume: `store_resume()` saves with `G_SaveGameNow(99)` (patch 10: `G_SaveGame` waits for a tic that
  never comes) and writes `retro-go/saves/doom/resume.txt` (IWAD, PWAD or "", save path) after the save; boot
  removes the record before using it (resume once; a crash while loading doesn't loop), skips the picker and
  passes `-loadgame 99`. The smoke test's resume-store/resume-load cover the engine part.
- Statistics (patch 12): retro-go's per-second `STATS` line at info level; `BUSY` excludes `I_uSleep` time
  (patch 11), including `TryRunTics`' spin waiting for the next tic (patch 15: `I_uSleep(2000)`; the target's
  `CONFIG_FREERTOS_HZ=1000`, not retro-go's 100, lets `rg_usleep` sleep whole 1 ms ticks and spin the rest: most of
  the wait idles, the next tic is seen at most 2 ms late; every app gets the finer tick), `R:p+f` = frames shown per second (max 35).
- Buffers in `app_main` and on the power-off path are static: `D_DoomMain` never returns, and the main task's
  8 KB stack is retro-go's minimum. Patch 11 also silences sound before `RG_EVENT_SHUTDOWN` frees the zone heap.
  In PrBoom's sources `malloc`/`realloc`/`free` are `Z_*` macros (`z_zone.h`): never NULL; when memory runs out
  they purge `PU_CACHE` and retry, then `I_Error`, so a missing NULL check there isn't a bug.
- Power-safe saves (patch 16): `M_WriteFile` (only savegames use it) writes `<name>.tmp`, renames the old file to
  `.bak`, the `.tmp` into place, removes the `.bak`: FatFs `f_rename` refuses an existing target, so no single
  atomic replace. `M_RecoverFile` restores a `.bak` when `<name>` is missing; every reader calls it first
  (`M_ReadFile`, `M_ReadSaveStrings`, main.c's resume check). The smoke test's play scenario simulates both cuts.
- Partition table: the target sdkconfig points the build's size check at rg_tool.py's generated
  `../partitions.csv` (3 MB app), as retro-go's targets do; the real table is our `partitions.csv`.
- Controls: retro-go's Doom binds A fire, B run/strafe, START use, SELECT next weapon, MENU Doom menu (held:
  retro-go menu), OPTION retro-go options. ByteBoi C is START; C+A/B/Up are virtual SELECT/MENU/OPTION. A virtual
  key only replaces exactly its source keys, hence use on C rather than on a combination.

Hardware (ByteBoi 2.x; v1.1 above; from ByteBoi-Library and CircuitMess's anatomy guide): ESP-WROOM-32 (4 MB flash, DIO) with
an external Lyontek LY68L6400 PSRAM (64 Mbit, ESP32 maps 4 MB of it; CS GPIO16, CLK GPIO17), ST7789 320x240
(portrait panel in landscape) on SPI2 (SCK 26, MOSI 33, DC 21, RST 27, no CS), backlight GPIO18 active low,
74HC165 buttons (data GPIO4), DAC speaker GPIO25 with amplifier shutdown GPIO13 (high = off), battery GPIO36 via
a 4:1 divider (3650-4100 mV = 0-100%). The CircuitMess library draws its games at 160x120 doubled; the panel
itself is 320x240.

## CI and the browser installer

- `.github/workflows/build.yml`: smoke-test job (ubuntu-latest plus `gcc-multilib` for `-m32`), firmware job
  (`tools/build.sh` in a digest-pinned `espressif/idf:v5.4.1` container, which lacks `rsync`/`patch` until
  installed), and on `v*` tags a release job (the only one with `contents: write`: `retro-byteboi.bin`, the whole image
  at 0x0, also for updates) and a GitHub Pages job. Actions are pinned to commit SHAs
  (version in a comment); Dependabot updates them and the retro-go submodule weekly (`.github/dependabot.yml`).
  Both jobs were checked in Docker (ubuntu:24.04 amd64; the IDF image); smoke-test numbers match the local run.
- `web/`: ESP Web Tools 10.4.0 from npm, SHA-512 pinned, served from the site. One part, the whole image at 0
  (`web/build.sh` refuses an image without the bootloader's 0xE9 at 0x1000, i.e. the app alone).
  `"new_install_prompt_erase": true`: without it ESP Web Tools erases the whole chip on every install (no Improv
  Serial); erasing is harmless here (saves and retro-go settings are on the SD card, no NVS use without
  networking) but optional. The page can't back up the stock firmware; README's esptool steps do.

## Conventions

- GPL v2 (retro-go, PrBoom). WADs are never committed: `wads/` (git-ignored) holds Freedoom 0.13.0 for testing
  (freedoom1.wad, freedoom2.wad; BSD licence; SHA-256 checked against the release's CHECKSUM).
