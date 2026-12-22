# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Retro-ByteBoi (formerly ByteBoi-Doom): ESP32 firmware running retro-go's Doom (`prboom-go`, PrBoom 2.5.0) on a CircuitMess ByteBoi,
revisions 1.1, 2.0 and 2.6, from one image, with retro-go's `launcher`, `retro-core` and `gwenesis` alongside (the
apps of retro-go's byteboi-rev1 target; retro-core without SNES, Lynx, Game & Watch, PC Engine and ColecoVision, patch 24) and
our own `duke3d` app (Chocolate Duke3D, `duke3d/`); and a second image, the more-games one, with our `opentyrian`
(`opentyrian/`), `celeste` (`celeste/`), `wolf3d` (`wolf3d/`) and `cavestory` (`cavestory/`) apps on the shared ByteBoi platform `games/common/`. Our patches are Doom's and the shared target's; the emulators are
stock but for gnuboy's SRAM save (41) and gwenesis's speed (48-51). WADs, ROMs, GRPs and savegames are on the SD card. README.md covers flashing, the SD layout (WADs, Duke's GRP;
the emulators' ROM folders, BIOS files) and controls, briefly; DEVELOPMENT.md building, testing (PC, esp-emu, the
first device test), performance and CI; PATCHES.md what each patch (Doom's, Duke's, Tyrian's, Celeste's, Wolf's and Cave Story's) does: keep it in step. Sibling projects: the CircuitMess sources in `/root/work/src/byteboi/`
(ByteBoi-Library is the hardware reference), and CGB-Bit / Anarch-Bit in `/root/work/src/bit/` (same patterns).

## Commands

```shell
git submodule update --init
. ~/esp/esp-idf/export.sh             # ESP-IDF v5.4.1 builds it; retro-go supports 4.4-5.3 officially
tools/build.sh                        # -> build/retro-byteboi.bin, build/retro-byteboi-more.bin (whole flash images, write at 0x0)
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 build/retro-byteboi.bin
idf.py -C build/retro-go/prboom-go -p /dev/ttyUSB0 monitor
tools/get_freedoom.sh                 # Freedoom 0.13.0 into wads/ (SHA-256 checked); the PC tools need it
tools/smoke_test.sh                   # PC, ASan/UBSan, ~13 min: attract, play/save/load, all maps, resume, demo, 120 min soak; both IWADs
tools/smoke_test.sh <iwad> <demo>     # demo mode only: -playdemo that lump to its end (vanilla: exact tic count)
tools/soak_forever.sh [<log dir>]     # both smoke tests on new seeds until one fails (Duke serial, DOOM_WORKERS=4 Doom loops); build/soak/summary
tools/make_demo.sh                    # PC: regenerates demo.gif (Freedoom 1 DEMO1, -playdemo; Pillow, gifsicle)
web/build.sh <out dir> build/retro-byteboi.bin build/retro-byteboi-more.bin <version>   # browser installer site (CI does this on v* tags)
duke3d/tools/get_shareware.sh         # Duke Nukem 3D 1.3D shareware into duke3d/data/ (SHA-256 checked)
duke3d/tools/make_demo.sh <grp>       # PC: regenerates duke3d/demo.gif (full game's GRP: DEMO1's first 20 s; Pillow, gifsicle)
duke3d/tools/make_launcher_images.py  # redraws duke3d/launcher/*.png, the launcher's Duke tab (our own art; Pillow, DejaVu)
duke3d/tools/smoke_test.sh            # PC, ASan/UBSan, ~9 min: title, new game, walk, fire, save, load, sound, music, power-off + resume, cut saves, other GRP's record, menu quit, 120 min soak
idf.py -C build/retro-go/duke3d -p /dev/ttyUSB0 monitor
tools/get_esp_emu.sh                  # Espressif's ESP32 emulator esp-emu 1.5.0 into build/esp-emu (SHA-256 checked)
tools/emu_test.sh [secs]              # the built images in esp-emu, ~16 min: launcher v1.1/SPI SD, Doom v2.6/SDMMC, Duke v2.0/SPI; more image: launcher v2.6 with a main-image card, Tyrian v2.6 to its demo (+150 s), Tyrian without data v2.0, Celeste v2.0, Celeste without data v2.6, Wolf3D v2.0 to its signon, Wolf3D without data v2.6, Cave Story v2.0 to its title, Cave Story without data v2.6, Doom v2.0; ONLY="<runs>", KEEP=<dir>
opentyrian/tools/get_data.sh          # Tyrian 2.1 (freeware) into opentyrian/data/ (SHA-256 checked)
opentyrian/tools/smoke_test.sh        # PC, ASan/UBSan, ~2 min: stack frames, OPL vibrato, title, play, save/load, cut saves, power/resume (a level, the Game Menu, the shop, after a level), 120 min soak
opentyrian/tools/make_data.sh <dir>   # tyrian-data.zip (roms/tyrian, no DOS tools; the release attaches it)
opentyrian/tools/make_launcher_images.py  # redraws opentyrian/launcher/*.png, the Tyrian tab (our own art)
celeste/tools/make_data.sh <dir>      # <dir>/roms/celeste + celeste-data.zip: ccleste's data, its Ogg music to raw PCM (stb_vorbis, pinned, SHA-256)
celeste/tools/smoke_test.sh           # PC, ASan/UBSan, <1 min: title, missing data, slow card, fade-out, held keys, play, pause, power/resume, stale resume, cut saves, music-off resume, 120 min soak
celeste/tools/make_launcher_images.py # redraws celeste/launcher/*.png, the Celeste tab (our own art)
wolf3d/tools/make_data.sh <dir>       # <dir>/roms/wolf3d + wolf3d-shareware.zip: id's 1.4 shareware (curl, 7z; SHA-256 checked)
wolf3d/tools/smoke_test.sh            # PC, ASan/UBSan (g++-multilib), ~8 min: title, no data, demo, heap, play, PC speaker, settings kept on a failed start, held keys, next weapon, save/load, cut saves, game over, power/resume (in a level, in its menu, on the intermission), stale/other-set resume, 120 min soak
wolf3d/tools/make_launcher_images.py  # redraws wolf3d/launcher/*.png, the Wolfenstein 3D tab (our own art)
cavestory/tools/make_data.sh <dir>    # <dir>/roms/cavestory + cavestory-data.zip: the freeware (SHA-256), extracted, sounds rendered by the PC build
cavestory/tools/smoke_test.sh         # PC, ASan/UBSan, ~6 min: stack frames, title, no data, stages, heap (12 stages < 2.5 MB), play, C combos, held keys, save/load, cut saves, power/resume (pause, inventory, map too), stale/cut resume, 120 min soak with stage hops
cavestory/tools/make_launcher_images.py  # redraws cavestory/launcher/*.png, the Cave Story tab (our own art)
tools/ym2612_test.sh                  # PC, seconds: patch 49's YM2612 (log replay, core 0's timers) against the stock one, reads and samples
```

The smoke test covers the engine and patches, not the device side (display, buttons, SD, audio) or the emulators.
`tools/emu_test.sh` boots the real image headless in esp-emu (ROM, bootloader, retro-go's drivers, SD on SPI and SDMMC by
eFuse revision, PSRAM, the ESP32's faults) and fails on a panic, a reboot, an `E (`/`[error]` line, a missing milestone
or under `MIN_STACK` (2048) bytes of main-task stack left at the least (retro-go's `STACK`, exact: no timing involved),
or under `MIN_TASK_STACK` (768) for the other tasks' least (`TASKS:<name>=<bytes>`, patch 43; retro-go's own `rg_spi`
is ~910). It found Doom's 8 KB stack at 748 bytes left, Doom's 2 KB sound task at 608 and Duke's 11 kHz I2S failure. Not emulated: cache, SPI and flash timing
(its frame rates mean nothing: measure on a device), the display and buttons (no parts yet: SPI parts need a CS pin,
the display has none), the DAC. Espressif's QEMU lacks GP SPI and I2S; Wokwi's free plan stops after 5 minutes of a
CPU capped near 8 MHz, before Doom's display is up, and has no SDMMC. A build that
succeeds doesn't show the target settings took effect: check `build/retro-go/prboom-go/sdkconfig` and the ELF's
symbols/strings for what a change is meant to do.

## Architecture

- `retro-go/` is a git submodule (ducalex/retro-go, pinned), never edited in place. `tools/build.sh`
  (`tools/patch_retro_go.sh`) copies it with `target/byteboi-2/` in its `components/retro-go/targets/` to a scratch
  tree, applies `patches/*.diff` there in name order with `patch -F0`, and rsyncs the result to `build/retro-go/` by
  content (unchanged files keep their times: incremental rebuilds; patching in place rewrote every patched file,
  config.h too, at every build; retro-go's own component still recompiles in every app: its `RG_BUILD_TIME` flag), runs
  `rg_tool.py --target byteboi-2 --no-networking build <apps>` (the app rows of `partitions.csv`), `idf.py
  bootloader`, and merges bootloader (0x1000) + `partitions.csv` (0x8000) + each app at its partition's offset with
  esptool, failing when an app outgrows its partition (esptool doesn't check). A patch is made against the
  submodule's files; keep the file's line endings (`prboom-go/main/main.c` is CRLF; edit with `newline=''`).
- `target/byteboi-2/config.h`: retro-go's target macros (`RG_*`). Retro-go configures pins at compile time; the
  2.x revisions differ in the SD interface (2.0: SPI on SPI3, CS GPIO2; 2.6: SDMMC slot 1, 1-bit, fixed pins
  14/15/2) and the shift register's clock/load pins (2.0: 15/0; 2.6: 22/19). The display on every revision:
  landscape is MADCTL MV|MY (`RG_SCREEN_ROTATION` 5): CircuitOS's `Display::begin` runs LovyanGFX at rotation 3 and
  keeps it for ByteBoi's rotation 1 (MV|MY|ML at offset_rotation 0), as retro-go's byteboi-rev1 sends MY|MV;
  LCMCTRL 0x2C's XBGR inverts MADCTL's BGR bit, so `RG_SCREEN_RGB_BGR` 0 is BGR on the panel, as LovyanGFX's MADCTL
  BGR with LCMCTRL 0x0C; SPI mode 3 as ByteBoi-Library (patch 25); neither confirmed on a device yet. The rest of
  `RG_SCREEN_INIT` is LovyanGFX's Panel_ST7789 list (VCOMS 0x28, VRHS 0x10, RAMCTRL, its gamma; PORCTRL/FRCTRL2 at
  reset values), as the stock firmware; MADCTL leaves out LovyanGFX's ML/MH (refresh order only). v1.1
  (ByteBoi-Library Pins2, panel2) is 2.0 with its ST7789 turned 180 degrees (LovyanGFX offset_rotation 2: MADCTL
  MV|MX, `RG_SCREEN_ROTATION` 3), charging on GPIO35, an RGB LED on 22/23/19 (driven off in `RG_CUSTOM_PLATFORM_INIT`) and another battery divider
  (library: 11 dB, 0.587 * raw counts + 1694, 3650-4000 mV; patch 32 reads it so). Its PSRAM
  is assumed (the v1.x pin maps leave GPIO16/17 free). `byteboi_revision()` (`BYTEBOI_V1_0`/`V1_1`/`V2_0`/`V2_6`,
  defined in rg_system.c by patch 17, read once, first in `platform_init`) follows ByteBoi-Library's `initVer`:
  eFuse BLK3 word 0, bits 0-6, 1 = v2.0, 2 = v2.6 (CircuitOS `HWRevision::get()`: `REG_GET_FIELD(
  EFUSE_BLK3_RDATA0_REG, EFUSE_ADC1_TP_LOW)`), anything else a v1.x: v1.0 if an I2C device acks 0x74 on SDA 23 /
  SCL 22 (bit-banged on GPIO with the internal pull-ups; SDA held low with SCL high gets up to 9 clocks first, the
  I2C driver's bus recovery, patch 38; a line low at idle or a released bit read back low counts
  as no device: v1.1's LED sits on those pins. Not the I2C driver: its IRAM interrupt code overflowed retro-core's
  IRAM, which is full: watch it), else v1.1. v1.0
  (ILI9341 sharing SPI with SD, buttons/backlight/charging on a PCF9539 expander) is refused in every app right after
  `platform_init` (patch 38: before SD, display and audio drive its pins as a 2.x's; deep sleep, log only). Pin macros are run-time expressions (fine where retro-go only passes them to
  functions) and `RG_STORAGE_USE_SDMMC()` picks the SD path (patch 02).
- `target/byteboi-2/sdkconfig`: the target's `SDKCONFIG_DEFAULTS` (from retro-go's byteboi-rev1), plus per app
  `target/byteboi-2/<app>.sdkconfig` (env.py's `build_app` adds it: `prboom-go.sdkconfig`, Doom's 16 KB main task).
  ESP-IDF reads them only when it creates the app's `sdkconfig`, so `tools/build.sh` deletes that when one is newer;
  check `build/retro-go/prboom-go/sdkconfig` after changing it. PSRAM at 80 MHz (flash at 80 MHz too, QIO: the image header says DIO, IDF's scheme, and our bootloader switches the
  chip to quad; a flash chip without QIO wouldn't start the apps, a DIO image recovers it; works on a v2.6): the
  ByteBoi's external Lyontek LY68L6400 is 64 Mbit, which needs no SPI host at 80 MHz (a 32 Mbit chip would,
  and v2.0 needs both hosts: LCD on SPI2, SD on SPI3); `SPIRAM_OCCUPY_NO_HOST` makes a 32 Mbit chip abort at
  boot instead. Cache workaround on, and `CONFIG_ESP32_REV_MIN` 0 (retro-go's 1 refused a rev-0 chip at boot; rev 0's
  PSRAM limit is a CLK shared with flash, ours is GPIO17). Our own bootloader (`CONFIG_APP_BUILD_BOOTLOADER=y`).
- Performance: patch 04 moves PrBoom's renderer hot functions (point-filtered column/span drawers, planes, segs,
  BSP, all of `r_things.o`, the column flushes; ~19 KB) to IRAM with an ESP-IDF linker fragment: each ESP32 core's cache serves both
  flash code and PSRAM data, and Doom's textures and zone heap are in PSRAM. Fragments can't name compiler clones
  (`R_DrawVisSprite$isra$0`), hence the whole object. Check placement with `xtensa-esp32-elf-nm` (IRAM is
  0x4008xxxx-0x4009xxxx). retro-go already builds PrBoom with `-O2` (its component's options) and the rest `-Os`;
  keep it so. Patch 34: `I_FinishUpdate` copies the frame (`update`, internal, `screens[0]`) to `shown` (PSRAM)
  and sends that while Doom draws the next one, as Duke's `port_present` (retro-go's waited for the ~31 ms
  transfer); the low-battery icon is drawn on `shown` only. Not measured on the device yet. `shown` can't be
  internal: Doom has ~23 KB of internal heap free in play (esp-emu STATS), the copy is the overlap's price. Patch 39:
  `rg_display_sync(true)` blocks on a binary semaphore the display task gives as it takes a frame off its queue
  (it spun core 0 for up to a transfer; a 1-tick delay would cost up to 1 ms a frame).
  Genesis (gwenesis), measured on a v2.6 (`STATS`, Golden Axe): ~60% speed, ~28 ms a frame on core 0 (68000 + VDP ~14,
  Z80 ~5, YM2612 ~9; frameskip already at retro-go's maximum, 5: drawing isn't the cost). Patch 48: the bus, VDP,
  YM2612, Z80 glue, `m68k_run` and `ExecZ80` in IRAM (linker fragment, ~40 KB; the 68000's handlers, 220 KB, and jump
  table, 245 KB, can't fit; IRAM ~9 KB left: watch it). Patch 49: the YM2612's samples on core 1 a frame behind
  (`ym_task`): core 0 logs each write at its sample index (`ym2612_log`, PSRAM) and keeps a copy of the timers, whose
  flags the CPUs read; core 1 replays the log and submits the audio; core 0 waits for it at a frame's end (the audio
  still paces the game) and before init/reset/save/load. `tools/ym2612_test.sh` checks it against the stock chip.
  Patch 50: VRAM (64 KB) internal, the frame surface PSRAM (the surface was allocated first and left VRAM to PSRAM).
  Patch 51: the 68000's jump and cycle tables (245 + 61 KB, flash) packed: a 16-bit index per opcode into the ~1700
  distinct (handler, cycles) pairs, `m68ki_tables_packed.h`, written by `tools/m68k_tables.py` (run by
  `tools/patch_retro_go.sh`, checked against the source tables) from the `_full` ones (gwenesis's stop at 0xEFC0:
  line F read past the table); the cycles still read after the handler (`m68k_set_irq_delay` changes `REG_IR`).
  Patch 52: retro-go's unzip inflates with the bundled miniz (`libs/miniz`, inflate only), not the ESP32 ROM's
  `tinfl_decompress`: ROM code lacks `CONFIG_SPIRAM_CACHE_WORKAROUND`'s fix, and on a rev 1 chip (v1.1) its inflate into
  PSRAM gave the same wrong bytes at every load (Golden Axe, Gley Lancer zips: their checksum screens, red; the loose
  `.gen` was right; esp-emu's chip is a v3.0, which hasn't the bug: no emulator shows it). The unpacked file's CRC-32
  is checked too. Any ROM routine (`esp32.rom.ld`'s PROVIDEs: `nm` shows an address under 0x40070000) writing or reading
  PSRAM is suspect; `rg_crc32` still uses ROM `crc32_le` (reads only; the launcher's cover-art CRCs).
  Measured with 48-51 and QIO (v2.6, YM2612 and Z80 on): 50-59 FPS (85-98% speed), BUSY 70-95% (~17.5 ms a frame in
  busy scenes), frameskip still at its maximum, 49 KB internal heap free. With YM2612 and Z80 both off gwenesis submits no audio: nothing paces it.
- Apps (`partitions.csv`, 4 MB): launcher ota_0 (what the bootloader starts with otadata blank), retro-core,
  prboom-go, gwenesis, duke3d (ota_4; the image is 0xFF over otadata, so a whole flash starts the launcher; keep the subtypes for updates
  written app by app); otadata in the gap below 0x10000 (NVS shrunk to 16 KB; unused without networking). The Duke tab's background,
  banner and logo (`duke3d/launcher/`) are appended to the launcher's `images.c` by `tools/patch_retro_go.sh`, not
  through retro-go's `gen_images.py` (upstream's images.c lags its `themes/default`: regenerating changes others). Builds
  (release, always: `target/byteboi-2/env.py` wraps rg_tool's `build_app`; info-level logs, `RG_LOGD`/`RG_LOGV`
  compiled out): launcher 444 KB, retro-core 644 KB (patch 24: SNES, Lynx and Game & Watch were 310 KB, PC Engine 49 KB; ~60 KB of room now), prboom-go 831 KB, gwenesis
  827 KB (979 before patch 51), duke3d 975 KB (retro-core's IRAM: ~3 KB left): the flash is full, each partition its app rounded up to 64 KB when it was made (4-17 KB of room, but gwenesis since patch 51: launcher 68 (64 KB from gwenesis for the more-games image's tabs:
  one launcher binary for both images), prboom-go 65 (patch 52's inflate left it 1 KB: it took 64 KB from gwenesis, now
  at 0x220000; retro-core's size can't shrink, it's 4 KB over 0xA0000); gwenesis 70,
  duke3d 49 KB with the one spare 64 KB). Moving a partition boundary means rebalancing the others.
  The more-games image (`partitions-more.csv`, `build/retro-byteboi-more.bin`): launcher, then in priority order OpenTyrian,
  Celeste, Wolf3D, Cave Story, Doom last only if it fits: opentyrian ota_1 (0xb0000, 622 KB), celeste ota_2
  (0x80000, 432 KB), wolf3d ota_3 (0xc0000, 733 KB), cavestory ota_4 (0xa0000 at 0x280000, 574 KB), prboom-go
  ota_5 (0xe0000 at 0x320000): the flash is full (Cave Story 66 KB of room, Doom 65; more and Doom leaves). The same launcher and prboom-go binaries
  (an app runs from any partition; the launcher hides tabs whose partition is missing). OTA subtypes must run from
  ota_0 without a gap (IDF's bootloader picks `ota[seq % count]`, `esp_ota_set_boot_partition` refuses a subtype
  >= the count: esp-emu's more-doom run booted the launcher with Doom at ota_5): a new app takes the next one. retro-go switches apps through otadata and keeps booting the last one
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
  become patches (05-09, 44); idioms touching valid memory get per-file exemptions in `smoke_test.sh`, with reasons.
  Soak (both games' smoke tests): `SOAK_MINUTES` (120) of game time of random ByteBoi buttons, menus included
  (Doom: `smoke_test.c`'s `soak`, a random map every 2 min; Duke: pc_platform.c's `random:N:SEED` step, `STATE`
  lines end `clock=<ms>`). The games' own Quit is in reach: a run that quits ends early, and the script runs again
  for the time left (Doom's `soak.ms`, Duke's last `clock=`). `SOAK_SEED` (printed; default the time) repeats one.
- Power in the other apps (patch 38, rg_system.c): `rg_system_tick` (every app's own task, retro-go's menus too)
  runs Doom's scheme for apps without `BYTEBOI_APP_OWN_POWER` (target config.h: `RG_PROJECT_APP` is prboom-go,
  duke3d or a games/common app: opentyrian, celeste, wolf3d, cavestory; one setting `byteboi_app_power_tick` without
  being listed panics in `rg_system_tick`, patch 40: both schemes ran, 38's powering off without the resume): key-change idle for `NS_GLOBAL` "AutoSleep" (the launcher's/emulators' options), dim, 1% for 10 s, 0% at
  `rg_system_init`'s end, then `byteboi_power_off` (Doom's `power_off` without the resume). No emulator state is saved;
  gnuboy writes its cartridge SRAM on `RG_EVENT_SHUTDOWN` when dirty (patch 41; before, only at MENU or its autosave
  timer, off by default); nes, sms and gwenesis keep no save RAM here. Doom and Duke set
  `byteboi_app_power_tick` (target config.h), which `rg_system_tick` calls until the shutdown starts (patch 40):
  their own `power_tick` then runs in retro-go's menus and Doom's WAD picker too (their game loops block there;
  patch 38's tick leaves own-power apps alone). Doom's power-off from a menu saves as from `I_StartTic` (the menu
  opened there); Duke's waits `SAVE_WAIT_US` for `port_game_loop`, which a menu blocks, then goes without the save. Battery level: `RG_BATTERY_UPDATE_THRESHOLD` 0 (retro-go's 1% hysteresis
  held a falling level up to 1% high).
- Power (patch 11, `prboom-go/main/main.c`, after CGB-Bit/Anarch-Bit): `power_tick()` runs in every `I_StartTic`
  and, from patch 40, every `rg_system_tick` (retro-go's menus and the WAD picker, which block `I_StartTic`): idle (no key changes: a held key isn't input, patch 30)
  for the "Auto sleep" setting (patch 18: Off/1/5/15/
  30 min, default 5, `NS_APP` "AutoSleep"; read in `app_main` before patch 40's tick is set, patch 46: the WAD
  pickers run before `I_Init`) -> `power_off()`, dimmed 10 s before by LEDC fades on retro-go's
  backlight channel 0 (inverted output; `rg_display_set_backlight` would persist the dim value; the ESP32 can't
  stop a fade and a fade's start blocks in the driver until the running one ends, so `power_tick` holds a change
  until `fade_end`, except with a menu key down, patch 20);
  battery from `rg_input_read_battery()` (input task, every 2 s) plus `BYTEBOI_GPIO_CHARGING` (GPIO39, v1.1 GPIO35;
  high = charging, in target config.h): ByteBoi-Library's thresholds on its whole percents, icon at 15% or less,
  power-off after 10 s at 1% or less and at boot at 0%; readings under 3 V are ignored. The reading is the
  library's (patch 32, `byteboi_battery_mv` in rg_input.c, `RG_BATTERY_ADC_ATTEN`/`RG_BATTERY_ADC_VALUE` hooks):
  2.x at 2.5 dB, eFuse-calibrated mV x 4 or without calibration 1.0683 * counts - 197; v1.1 at 11 dB, 0.587 *
  counts + 1694. retro-go's 11 dB with its 1100 mV default reference was ~±400 mV off uncalibrated, so patches
  11/22 had turned battery handling off there and on a v1.1; the library's fits replace that. v2.6's battery reference switch (GPIO32;
  v2.0's GPIO32 is SD MOSI) is driven low in `RG_CUSTOM_PLATFORM_INIT` (target config.h). `power_off()` mirrors ByteBoi-Library `shutdown()`
  (backlight/amp held off, no wake source, RTC domains off: each `esp_sleep_pd_config` ON then OFF, as patch 38's and
  Duke's: IDF 5 counts a domain's users and a lone OFF took it to -1, an `assert` that rebooted instead of powering off,
  a device log after 5 minutes' auto-sleep; esp-emu and the PC tests never power off) then `rg_system_sleep()`; `RG_CUSTOM_PLATFORM_INIT`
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
  Patch 26: `I_GetTime` in 64 bits (`ms * 35 * 100` overflowed `int` at 613 s; upstream's too); patch 37: counted
  from the last `realtic_clock_rate` change (scaling the whole uptime jumped the clock at a Speed change, and the
  single-player `D_BuildNewTiccmds` doesn't clamp: a tic burst). Duke's `port_present`
  ticks once per frame with the whole frame time: its `BUSY` is always ~100%, its `FPS` the frames drawn; and
  `port_sleep_us` (only `_idle`: patch 19's waits, no frames) once a second, else retro-go's monitor (3 s without
  a tick) took the app for hung: MENU there showed "App unresponsive", a 2 s hold `RG_PANIC`ked.
- Buffers in `app_main` and on the power-off path are static: `D_DoomMain` never returns, and the main task's
  stack is prboom-go.sdkconfig's 16 KB (retro-go's 8 KB had 748 bytes left on the title demos in esp-emu: the
  renderer's BSP walk recurses; 9.5 KB left now). The sound task has 3 KB (patch 43: in 2 KB, 608 bytes left), at rg_display's priority 6 (patch 58: at 2 the display's frame conversion held it up). Patch 11 also silences sound before `RG_EVENT_SHUTDOWN` frees the zone heap; patch 35 parks the sound task
  there too, as Duke's (`rg_audio_submit` returns at once once the output is down: it spun until the sleep).
  In PrBoom's sources `malloc`/`realloc`/`free` are `Z_*` macros (`z_zone.h`): never NULL; when memory runs out
  they purge `PU_CACHE` and retry, then `I_Error`, so a missing NULL check there isn't a bug.
  The zone keeps everything as cache until `malloc` fails: PSRAM is always nearly full, and what counts is what it
  can't purge (`PU_STATIC`, i.e. locked lumps, and the level's). Patch 27: sound effects are read when first played
  and unlocked 200 ms after last in use (`I_GetTimeMS`: Speed scales `I_GetTime`); retro-go locked them all at start-up (Freedoom 1 1.4 MB, Freedoom 2 2.4 MB of
  ~4.2 MB), and Freedoom 1's first demo failed a 45 KB texture with 118 KB free in fragments (esp-emu, v2.6).
  Static is ~1.2 MB now (Freedoom 2 1.3 MB), the level's ~0.9 MB. tools/pc_platform.c mirrors it.
  Patch 28: `doom_sfx_t` packed: a `.zip` WAD is unpacked whole into memory and `W_CacheLumpNum` returns lumps where
  they sit, so a sound at an odd offset faulted its 16-bit header reads (Freedoom's are all even; the PC shim has
  no `.zip`, so no test reaches it: check the ELF reads the header with `l8ui`).
  Patch 29: `W_CacheLumpNum` returns an in-memory lump in place only 4-aligned, else copies it into the zone as
  for a file: p_setup.c and r_data.c read lumps as `int`/`short` arrays in place (a `.zip` WAD crashed on its
  first map). Patch 30 (main.c): `rg_storage_mkdir` of `saves/doom` at start (else `-save` falls back to the
  WAD's folder and resume finds nothing), held keys not activity, `doom_sfx_t`'s length 32 bits (it was a
  16-bit length plus padding: long sounds were cut), and the sound task mixes from its own copy of the channels
  (`voice_t`), taken under `channels_lock` once a buffer; a channel's `gen` (started) against `done` (the task
  saw it end) says whether it's busy, so a channel ending as `I_StartSound` picks it no longer drops the new
  sound. Patch 31: `rg_audio_submit` waits up to 100 ms for the audio lock (it tried once: a menu's volume or
  rate change dropped a buffer with "Failed to acquire lock!"). Patch 33: `I_SoundIsPlaying` works (retro-go's
  always said no, so s_sound.c never stopped a sound); a handle is the slot plus its `gen` x `NUM_MIX_CHANNELS`
  (`handle_channel`), so a stale one (a reused slot; s_sound.c keeps the old handle when `I_StartSound` fails) is
  ignored, and a stopped channel is free before the sound task lets go; tools/pc_platform.c mirrors the handles,
  not the gen/done split (single-threaded: a stopped channel is free at once there). Also
  retro-go's Speed below 1x goes back to 1x (`RG_EVENT_SPEEDUP`: 0.5x is 11025 Hz, under the DAC's minimum);
  patch 45 refuses a speed under the DAC's minimum in `rg_system_set_app_speed` for every app (19532 Hz: IDF's
  DAC clock is 160 MHz / (32 x rate), divider under 256; IDF logs, writes the bad divider and returns ESP_OK), so
  0.5x never reaches Doom's and Duke's handlers now.
  Patch 47: `G_LoadGame` during demo playback resets `consoleplayer`/`displayplayer` to 0, as it already left the
  demo's `netgame`: Freedoom 2's DEMO2 is co-op, viewed as player 2, and a one-player save left `players[1].mo` NULL
  for the renderer (upstream's; the soak's UBSan).
  Patch 36: the mixer counts every sample, centred on 128 (retro-go skipped value 0, unsigned 8-bit's lowest, as
  silence, and centred on 127); tools/pc_platform.c centres on 128 too. Patch 37: every `music_player` call under
  `music_lock`, the sound task's `render` too (core 1 rendered while core 0's `I_StopSong` freed the tracks; retro-go's
  race; not `channels_lock`: a render takes ms), `mus2mid` outside it; a sound lump with samplerate 0 is refused
  (factor 0: its first sample forever). The PC mixes in line: it can't show the race.
- Power-safe saves (patch 16): `M_WriteFile` (only savegames use it) writes `<name>.tmp`, renames the old file to
  `.bak`, the `.tmp` into place, removes the `.bak`: FatFs `f_rename` refuses an existing target, so no single
  atomic replace. `M_RecoverFile` restores a `.bak` when `<name>` is missing; every reader calls it first
  (`M_ReadFile`, `M_ReadSaveStrings`, main.c's resume check). The smoke test's play scenario simulates both cuts.
- Partition table: the target sdkconfig points the build's size check at rg_tool.py's generated
  `../partitions.csv` (3 MB app), as retro-go's targets do; the real table is our `partitions.csv`.
- Duke Nukem 3D (`duke3d/`, ours, on the `chocolate_duke3D` submodule, pinned, never edited): `tools/patch_retro_go.sh`
  copies `duke3d/` (not its patches/, tools/, data/) to `build/retro-go/duke3d/`, and `duke3d/tools/patch_duke.sh`
  writes chocolate_duke3D plus `duke3d/patches/*.diff` (`-p1 -F0`; patched in a scratch tree, copied by content:
  unchanged files keep their times) into its `chocolate/`. rg_tool builds it as any app (patch 23: its table row,
  the launcher tab, `roms/duke3d/*.grp`; patch 57: one line, the largest GRP). Its own `sdkconfig.defaults` on top of the target's (its CMakeLists
  appends it to the env's `SDKCONFIG_DEFAULTS`): `SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY`, with
  `components/duke3d/linker.lf` mapping libduke3d.a's `.bss` and COMMON to PSRAM (1.9 MB; IDF's `extram_bss`
  scheme is only in esp_wifi's fragment). `duke3d/port/` replaces upstream's SDL `display.c`, audiolib `dsl.c` and
  `midi/sdl_midi.c` on `port/port.h`, whose backends are `main/main.c` (retro-go) and `tools/pc/pc_platform.c`
  (headless PC: virtual clock, scripted buttons, `STATE` lines, `record:` 20 FPS frames for the GIF; `-m32 -std=gnu17`: GCC 15's C23 rejects scriplib.h's
  `bool` parameter); `port/port.cmake` is the one source list. Relative
  paths go under `roms/duke3d` by link wraps (`port/paths.c`; FatFs has no current directory), saves and
  `DUKE3D.CFG` too. Buttons become DOS scancodes into `keyhandler()`, mapped by `ps[myconnectindex].gm` (game or
  menu); keys held across a switch are ignored until released, a virtual key's sources too (C+B's B released
  first left C, a fresh START: Enter in the menu C+B had just opened; the smoke test's `menukept`). Sound is pulled: a core-1 task (priority 6, rg_display's: below it the
  display's frame conversion, ~73% of the core, held its mixes up for a frame, Tyrian on a device) calls
  `port_audio_mix` (`MV_ServiceVoc`) at the game's 11025 Hz and sends each frame twice: the internal DAC's I2S mode
  can't run under ~19.5 kHz (IDF's `i2s_calculate_adc_dac_clock`: 160 MHz / (32 x rate) under 256; esp-emu showed it). The game runs in the main task (`CONFIG_ESP_MAIN_TASK_STACK_SIZE` 40 KB in its sdkconfig.defaults; a task of
  its own let `app_main` return, and retro-go's monitor reads the main task's stack every second; `saveplayer`'s and `loadplayer`'s
  frames are 20 KB each, `scriptptrs[MAXSCRIPTSIZE]`: the resume save's direct calls reach ~25 KB, from the ELF's
  `entry a1, N` frames, which miss recursion and calls through pointers: esp-emu's `STACK` is the measure, 17 KB left at
  the least through a resume load, play and the auto-sleep resume save); `exit()` is wrapped to
  `rg_system_exit()`. ESP-IDF 5's `int32_t` is `long` and the game mixes it with `int`: the component compiles with
  `__INT32_TYPE__=int`, `__UINT32_TYPE__=unsigned int`. The ESP32 faults on misaligned 16/32-bit accesses (patches
  03, 05, 06, found by the PC test's UBSan); patch 09 leaves 640 KB free after the art cache (it takes the largest
  PSRAM block). Performance (not measured on a device yet): patch 10 sizes the engine's tables for 320x200, not
  1600x1200 (PSRAM -170 KB, the per-column ones ~640 B; rows 320: dying tilts the view, drawn into a 320x320 tile,
  which overran `ylookup`/`lastx` at 200 and set `xdim` to 64960); `components/duke3d/linker.lf` puts the renderer's code in
  IRAM (draw.c, fixedPoint_math.c, engine.c's scan loops, and its sprite and sector-walk functions: `drawsprite`,
  `wallmost`, `owallmost`, `scansector`, `wallfront`, `bunchfront`, `spritewallfront`; plus the sound path on core
  1: mvreverb.c whole, mv_mix.c's float mixers and resamplers (built without clones, as engine.c), multivoc.c's
  `MV_Mix`/`MV_ServiceVoc`, port/audio.c whole, the OPL synth's OPL2 path: dbopl.c's `Chip__GenerateBlock2`,
  `Channel__BlockTemplate` and its sm2FM/sm2AM entries, the `Operator__TemplateVolume*` steps, opl.c's
  `OPL_Render_Samples`: ~48 KB, under 1 KB left: a bigger build fails to link, move something back to flash) and its variables in internal RAM
  (draw.c's, video.c's, and engine.c's but a listed cold set, `reciptable` included: ~29 KB; mvreverb.c's,
  multivoc.c's but `MV_PanTable`, audio.c's, music.c's but its timbre bank: `port_music_mix`'s 1 KB buffer).
  esp-emu: 27-32 KB of internal heap left in play, as before them (small blocks fall back to PSRAM:
  `SPIRAM_MALLOC_ALWAYSINTERNAL`; where they land varies run to run). engine.c builds `-fno-common` (each variable
  its own section; the PC build's ASan skips its globals, `--param=asan-globals=0`: index -1 reads by design) and
  without IPA clones (`-fno-ipa-cp -fno-ipa-sra -fno-partial-inlining`: a fragment can't name `f$constprop$0`).
  The ldgen catch: an object is excluded from the archive's PSRAM rule only if its entry covers all its sections,
  and `.ext_ram.bss` precedes `.dram0.bss` in the script, so engine.c lists its cold sections, not its hot ones.
  The game draws into an internal frame it never redraws whole; `port_present` copies it to a PSRAM one the
  display task sends while the next renders (as the emulators' two surfaces), at `_nextpage` only:
  `_updateScreenRect` (printext256's debug text, DNCOORDS) does nothing, it sent a frame per line. A palette change goes with the next
  frame; a second change before one (a fade without new frames; SDL's 8-bit screen redrew), or 50 ms without one
  (`port_buttons`), resends the shown frame with it: resending at every change halved the frame rate during
  damage flashes (`displayrest`'s `palto` every frame). Patch 13: `saveplayer` takes
  the thumbnail itself when it's missing (the resume save) and locks it during the save; patch 14: the ANM
  player's and WAV header's misaligned reads (no ANM in the shareware: the PC test can't reach them); patch 15: the
  launcher's GRP (`port_grp_file`, main.c's `app->romPath`; the PC's NULL: upstream's search for duke3d*.grp, whose
  name match no longer reads before short names); patch 16: only the default key bindings (`port/input.c` sends
  them; a PC's DUKE3D.CFG broke the buttons, and in-game rebinding lasts until restart); patch 17: a blank
  thumbnail when `displayrooms` draws nothing (player outside every sector, clipping: the save read NULL);
  patch 19: game.c's key and sound waits (`while (!KB_KeyWaiting()) getpackets();` and empty ones: ordering
  screens, episode ends) call `_idle()` (events, 1 ms sleep), not a busy loop; patch 32 the start's 7 s logo wait
  too (it spun on `getpackets`, which reads no buttons: no key skipped it). A palette resend after 50 ms without
  a frame (`port_buttons`) can hold the next frame up to one transfer (~31 ms), once after a level load: inherent.
  Music (`port/music.c`): prboom-go's
  OPL player (oplplayer.c, dbopl.c, opl.c, opl_queue.c, midifile.c, compiled from `prboom-go/components/prboom`;
  only music.c sees their headers, which share names with the game's) mixed into `port_audio_mix`'s buffer after
  the voices, under a lock of its own (`port_music_lock`, main.c's `music_mutex`; the audio lock is released first:
  the game's sound calls waited for the render, Doom's patch 37 split them likewise), not while paused or at volume 0
  (the song waits, as Doom's). opl.c renders in chunks of a 256-sample buffer (patch 42: it held a second's, 44 KB
  here, 88 KB of Doom's PSRAM). The mixer and reverb are float (Duke patch 20: double was libgcc's soft-float per
  operation, the ESP32's FPU is single precision; check `MV_MixFP*`/`MixREVERBLeft` make no `__*df*` calls; the
  reverb buffer is 28 KB). Duke patch 21: `xyzsound`/`sound` change `Sound[].lock`/`.num`/`SoundOwner` under the
  audio lock (`DisableInterrupts`), from a voice's start to its count: `TestCallBack` lowers them on core 1; `loadsound`
  (a file read) stays outside. Duke patch 22: `probeXduke` with 0 items (every Y/N prompt) leaves `probey` as it
  was (it set 0, or -1 with UP: no key returned -1, Escape's answer, and the save menu after the overwrite prompt's
  No, `cmenu(351)` then the prompt's probe, read `ud.savegame[-1]`; the soak's UBSan). Duke patch 23: `CONSOLE_ParseCommand` returns when `strtok` finds no
  word (a command of spaces went to `strcmpi(NULL, ...)`: the soak bound Console to LEFT in the key setup menu). Duke patch 24: `opendemoread` refuses `ud.reccnt <= 0` (a
  recording's count is written by `closedemowrite` only with frames still buffered; a `demo1.dmo` on the card
  shadows the GRP's; `playback()` with an empty one returned without a frame or input, forever: the soak's hang). Duke patch 25:
  `prepwall` and `drawsprite` clamp every column's `lwall` into the texture, not only the ends (the perspective
  step `top/bot` goes wild when `bot` nears 0 between them; the 9 readers wrap only `>= width`: a negative column
  read before the tile, a SEGV in `mvlineasm4`, gdb at the soak's fault). Duke patch 26: `movesprite` checks
`dasectnum >= 0` before its LIZMAN-in-water test (`clipmove` left every sector: the undo block, entered for
`dasectnum < 0`, read `sector[-1]`; the soak's UBSan; upstream's). Duke patch 27: `menus()`'s mouse digital axes
page (menu 705) clears `text`, not `tempbuf`, before each row's `strcat` (the stack buffer was never cleared: a
`strlen` past its 512 bytes, the soak's ASan; upstream's typo). Duke patch 28: `MV_SetReverb(0)` frees the reverb
buffer under the audio lock (the SDL mutex is a no-op in `port/SDL.h`: the game, leaving an echo area, freed it
while core 1's `MV_FPReverb` read it). Duke patch 29: `savetemp` writes nothing from a NULL tile (`displayrooms`
drew nothing: a 16 KB `write` from address 0). Duke patch 30: `TestCallBack`, `stopsound` and `stopenvsound`
under the audio lock (`MV_Kill` calls the callback after releasing it: every game-side stop lowered the counts
unlocked, patch 21's race again). Duke patch 31: gamedef.c's three CON version prompts answer 'y' (`getch` read
the UART forever; patch 02 had answered the GRP's). Duke patch 33: `playanm` skips an ANM that `tryallocache`
(allocache's body, 0 where it called `reportandexit`) can't place: Atomic's LOGO.ANM (1.5 MB + 130 KB `anim_t`)
against the device's ~1.32 MB cache (patch 09's reserve), VOL41A/VOL43A/VOL4E3 too; a crash at every full-game
start (the shareware has no ANM: no test reached it; the PC's cache is `artsize`, it fits there). `reportandexit`
read free blocks' NULL `hand` (the panic hid its message). Duke patch 34: `cursectnum` -1 (a player outside every
sector: `processinput` kills one alive and reads sector 0 itself, a dead one stays -1) guarded where it indexes per
frame: `checksectors` returns (its lotag switch wrote `sector[-1]`), `displayrest`'s automap reveal, the HUD's
floor palettes (`myos`, player.c's `player_floorpal`: the weapon, masks, fists), `setpal`, `xyzsound`'s underwater
pitch and its and `pan3dsound`'s `cansee` from the listener's sector (muffled), `moveactors`' riders; processinput past its dead branch runs only for the living, upstream kills one at -1 (the CI soak's UBSan at SOAK_SEED=1797860521; `coords` and
`movedummyplayers`, debug and multiplayer only, left). pc_platform.c walks its script with `strtok_r`: the game's console (console.c) calls `strtok`, which
moved the script's place (the soak's "script ended without \"end\"" once a typed command ran). The PC's `port_audio_lock` counts, and aborts on a release
too many or a lock held at `port_present` (a deadlock on the device). `MUSIC_RegisterTimbreBank` turns Duke's Apogee bank (D3DTIMBR.TMB, 256 x 13 bytes: 128 GM
  programs, then percussion by note) into the GENMIDI lump the player reads (`W_*`/`Z_*` glue in music.c);
  Apogee's per-timbre velocity offsets are applied to the song's note-ons, its transpose less 12 (the player
  plays an octave above Apogee's driver: measured). The synth's variables go to internal RAM (linker.lf, ~14 KB).
  A parsed song is ~6 times its file (PrBoom's 20-byte `midi_event_t`; STREETS.MID 300 KB, shareware's largest; the
  file is freed once parsed), in PSRAM but blocks of 32 KB or less, which go to internal RAM first
  (`SPIRAM_MALLOC_ALWAYSINTERNAL`: small tracks' event arrays): 384 KB of reserve made E1L1's STALKER.MID quit the game ("Music: out of
  memory", esp-emu on a resume). A song with a time division of 0 or no ticks is refused (the player divides by
  it, or loops it without end under the audio lock). A song that doesn't fit is left out, the game goes on without music: `checked()` lets
  `MIDI_LoadFile`, which backs out of a NULL, see one while a song is read (outside the audio lock: the mixer would wait); elsewhere in the player it still
  exits. On `RG_EVENT_SHUTDOWN` main.c writes `DUKE3D.CFG` (the game does only when quit from its menu, and then exits
  into this event: patch 18 clears `setupread` after the write, which freed the script tree; the second write used
  it freed, a crash at every menu quit; the PC's `atexit` mirrors the event) and on
  `RG_EVENT_SPEEDUP` sets the speed back to 1 (retro-go's Speed scales the output rate, not the game).
  Power: Doom's (dimming, "Auto sleep" in `NS_APP`, battery icon drawn on the sent frame, not the game's, empty ->
  off, `power_off`) copied into `main/main.c`, `power_tick` in `port_buttons`. The resume save (`port/resume.c`,
  shared with the PC test) is slot 10 (patch 11: `gameR.sav`, `ud.savegame` has 10 names) plus `resume.txt`
  (the save's name, then the GRP: `port_grp_file()`, "" for the game's search; another GRP's record is left alone),
  loaded once via duke_main's `/10` (patch 11 takes the slot by `atol`). The save happens in `port_game_loop`
  (patch 11 calls it at the top of game.c's main loop): elsewhere a level may be half loaded with `MODE_GAME`
  set. Without a game in progress (title, demos: `playback()` loops on its own) or after 15 s, the power-off
  goes from `power_tick` without saving. A key change or the charger before then cancels it (`off_due` lasts as
  its cause; `powering_off` once `power_off` starts); a held key isn't input, as in Doom. The PC test's `power` step stores, the next run resumes. Power-safe
  saves (patch 12, `port/saves.c`): Doom's patch 16 scheme (`.tmp`, `.bak`, recover before every read:
  `loadplayer`, `loadpheader`, config.c's `readsavenames`, resume.c), `saveplayer` through `port_save_create`/
  `port_save_commit` ("SAVE FAILED" on `ferror`: `dfwrite` doesn't check). The PC test cuts slot 0 both ways
  between its two runs. `duke3d.tmp` is the game's own screen-capture file (`savetemp`, never read back), not ours.
  Untested on a device.
- OpenTyrian (`opentyrian/`, more-games image, ours, on the `opentyrian/upstream` submodule, pinned, never edited):
  Duke's layout. `tools/patch_retro_go.sh` copies `opentyrian/` (not patches/, tools/, data/, launcher/, upstream/),
  writes upstream plus `opentyrian/patches/*.diff` into its `upstream/` (`opentyrian/tools/patch_opentyrian.sh`) and
  `games/common/` as `components/byteboi_game`; patch 53 is its rg_tool row and launcher tab (patch 57: one line, A starts it; `roms/tyrian`,
  `tyrian.exe`, the whole name: its one entry, not the DOS tools' `.exe`s). `port/SDL.h`/`sdl.c` stand in for the SDL2 it uses (8-bit surfaces, events,
  an audio device pulled by the platform, `SDL_GetTicks64` minus `port_skip_time`'s skipped time); `port/video.c`
  replaces video.c and the scalers (the 320x200 frame to `port_framebuffer`); buttons are SDL key events
  (`port/input.c`: A Space fire, B LCtrl+LAlt sidekicks, C Return, MENU Escape; a virtual key's sources held after
  it are ignored until released, as Duke's: the smoke test's `menu-kept`). `SDL_PauseAudioDevice`/`Close` change
  the device under the audio lock (the PC aborts otherwise). Data via `-t <dir>`, saves and
  settings via `XDG_CONFIG_HOME` (file.c's own lookup: `saves/opentyrian`). `games/common/byteboi_game.c` is Duke's
  main.c made generic (`byteboi_game_t`: name, data dir and a file to check, frame size, main, shutdown, resume
  hooks): frame/shown surfaces, palette resend, battery icon, MENU hold, options' Auto sleep, power, the sound task
  (4 KB: Tyrian's mixer left 0.8 KB of 3; priority 6 as Duke's; a once-a-second `AUDIO:` line, its mixing and waiting) repeating 11025 Hz frames for the DAC, `__wrap_exit`; Duke keeps its own
  copy. Main task 24 KB (`opentyrian/sdkconfig.defaults`: esp-emu's 5.3 KB + JE_playCredits' 8.8 KB frame + 8 KB);
  statics (0.56 MB) to PSRAM (`components/opentyrian/linker.lf`), but opl.c's: the synth's code in IRAM, its variables
  and const tables internal (~12 KB; from PSRAM and flash a level's music took 33-76 ms per 11.6 ms buffer on a device). Patches: 01 help text bounds (ASan), 02 power-safe
  user files (`userFileOpen`/`fileClose` through `port_save_create`/`commit`/`recover`; a `File.error` keeps the old
  file: `tools/file_test.c`), 03 OPL vibrato in 64 bits
  (overflowed at 11025 Hz; `tools/opl_test.c`), 04 OPL `BLOCKBUF_SIZE` 128 (6 KB of blocks overflowed the sound
  task; output identical), 05 JE_loadMap's 76 KB of buffers static (a `movsp` frame: an `entry`-only scan misses
  those; the smoke test checks `-fstack-usage` for frames over 16 KB), 06 resume: `port_where` (title, Game Menu, in
  a level once its start saved "LAST LEVEL", slot 11/22); a power-off stores that slot (saving it first at the Game
  Menu, the shop's item list left unbought: `port_menu_settle`, game_menu.c) plus `resume.txt`, emptied (no user-file remove) before the next start loads it as the title's Load Game:
  the Game Menu before the level, as a death; 07 a weapon's firing position wraps at 8 too (it was tested before the
  step: a special weapon's bay left at 8 stepped to 9, past `attack[8]` and the others; the soak's UBSan at
  SOAK_SEED=1797835549), 08 `PORT_BETWEEN_LEVELS` from a level's end (`mainLevel = nextLevel`) to the next level's
  start: saved as at the Game Menu (`saveLevel` set there too: saves store it, `JE_loadMap` set it later), and
  `port_game_loop` in `waitUntilGetInput` (the end-of-level screen's wait draws nothing), 09 the OPL synth's
  per-sample envelope in float (double was soft-float per operation: music broken and slow in play on a device;
  check `adlib_getsample` and `operator_*` make no `__*df*` calls; the pitch tables stay double). PC (`tools/pc/pc_platform.c`): Duke's harness; `time()` wrapped
  (2000-01-01 on the virtual clock: the RNG seed and December's Christmas prompt); the emu cards carry
  `retro-go/cache/clock.bin` (mid-June) for the same prompt, which waits for a key. The title starts its demo
  after 30 s idle (more-tyrian's longer run reaches a level). Tyrian 2.1's zip carries the 1995 licence files;
  the freeware release superseded them (README). Untested on a device.
- Celeste (`celeste/`, more-games image, ours, on the `celeste/upstream` submodule: ccleste, no licence, README says
  so): Tyrian's layout (`tools/patch_celeste.sh`, patch 54's row and tab: `roms/celeste`, `celeste.p8` its
  entry). No SDL stand-in: `port/platform.c` is the PICO-8 callbacks (`Celeste_P8_set_call_func`) on the 128x128
  frame (sdl12main.c at scale 1: gfx.bmp/font.bmp read as palette indices, colour 0 transparent, `pal()` maps colours
  as drawn; its tile_flags read guarded: 128 entries, tiles to 255), the buttons (A jump, B dash, C pause; a virtual
  key's held sources ignored, Tyrian's mask; the title's "x+c" printed "a+b"), 30 FPS. `port/audio.c`: 23 WAVs
  (22050 Hz mono S16) in memory on 8 channels; music `mus*.pcm` (`tools/make_data.sh`: upstream's Ogg via
  `tools/ogg2pcm.c` on stb_vorbis) opened and read by `port_audio_read` on games/common's `game_read` task (the
  `audio_read` hook, 4 KB, below the sound task; `RG_EVENT_SHUTDOWN` waits up to 2 s for a read under way,
  `read_busy`, before retro-go unmounts the card) into a 372 ms ring the mixer takes from: a slow card drops the music
  out, never stalls the game or the sound task (an I2S output run dry repeats its last ~33 ms: a buzz; the driver's
  `tx_desc_auto_clear` would write 0, the internal DAC's rail, not its 0x8000 silence: a pop instead). The PC
  platform aborts on a read in the mixer; the smoke test's `slowsd:50` makes every read take 50 ms. Fades and loop (a fade out keeps reading the old track until the mixer reaches silence: the reader dropped its
  blocks, so the ring ran dry mid-fade and the file was read in a loop; a resume restores -1, no music, too: the
  title's track was asked for first). The app sets retro-go's filter Off once (`DispFilter` never stored): nearest neighbour to 240x240.
  Patch 01 `Celeste_P8_in_game()`. Resume (`port/resume.c`): state + camera + music + the shown frame (`_draw` moves
  clouds/particles, draws nothing while `freeze`) in `saves/celeste/resume.sav`, removed before use; its version word
  is FNV-1a of `port_build_id()` (the device: ELF SHA-256; the state holds a text pointer) xor the state size.
  Statics (79 KB) to PSRAM (linker.lf); main task 12 KB (esp-emu's title: 3.9 KB used). Untested on a device.
- Wolfenstein 3D (`wolf3d/`, more-games image, ours, on the `wolf3d/upstream` submodule: Intenseflow, Fabian
  Greffrath's Wolf4SDL, C++ on SDL3; id's licence or GPL v2): Tyrian's layout (`tools/patch_wolf3d.sh`, patch 55's
  row and tab: `roms/wolf3d`, whole names `vswap.wl6 vswap.wl3 vswap.sod vswap.wl1 vswap.sdm`: patch 55 matches a token with a dot against
  the whole name, the field 64 bytes; their order is patch 57's choice of set). `port/SDL3/` stands in for SDL3 (`port/sdl.c`: 8-bit surfaces, the screen surface
  copied to `port_framebuffer` at `SDL_UpdateTexture`, one audio stream pulled by the platform, its mutex
  `port_audio_lock`; `port/input.c`: key events, C Space+Return, C+A KEYD_MWHEELDOWN, C+B Escape, a virtual key's
  held sources ignored); `port/opl3.c` puts Nuked OPL3's interface on prboom-go's dbopl (src/opl3 left out). main.c:
  `--datadir <the launcher file's folder>`, `--game <its extension>`, `--configdir saves/wolf3d`, `--res 320 200`, `--samplerate
  22050`; `check_rom_file` (games/common: the launcher's file is the data check, else VSWAP.WL1); the shutdown writes
  the settings (`port_write_config`), once read (`port_game_start`: a set failing its check quits from InitGame, and
  the zeros it wrote turned the sound off). Patches: 01 `--datadir`, 02 digitized sounds mixed in place (the up-front S16
  stereo copy was 1.86 MB), 03 power-safe savegames, 04 resume hooks (`port_game_loop` atop PlayLoop's frame,
  `port_game_start` atop DemoLoop: loads, binds next weapon), 05 `SD_StopSound` before `CA_LoadAllSounds` frees the
  AdLib chunks (the mixer read a freed one), 06 PC speaker data at the file's offset 6 (PCSound's padding put it at
  8: 2 bytes past every sound), under the audio lock, 07 Save Game off when the menu opens out of a game (a lost
  game's save: weapon -1, a NULL latch), 08 signon pictures const (125 KB of `.data` in internal DRAM), 09 `port_game_loop` in the main menu's wait loop
  (the menu blocks PlayLoop and is Wolf's only pause), 10 `port_between_levels` from LevelCompleted to the next
  PlayLoop (ingame is off there), the intermission's wait ending on `port_power_off_due()` (games/common's: the
  next level loads, PlayLoop's first frame stores it). Resume
  (`port/resume.cpp`): magic + FNV-1a over `port_build_id()` and `extension`, then `SaveTheGame`; read whole, removed,
  loaded from memory (`fmemopen`: FatFs frees a removed open file's clusters); in progress = (`ingame &&
  playstate == ex_stillplaying` or `port_between_levels`) `&& !demoplayback` (true in a menu opened from the level, which blocks PlayLoop: patch 09
  stores from the main menu; in a submenu the power-off waits 15 s, then goes without; the PC harness too). The signon's "Press a key" waits forever (esp-emu's run ends there).
  Statics to PSRAM, wl_draw.cpp's code to IRAM (`noflash_text`, 14 KB), and the OPL synth (dbopl.c, port/opl3.c)
  whole: code IRAM, variables internal, as Tyrian's (IRAM 28 KB left), main task 24 KB (guessed:
  esp-emu only reaches the signon; the PC's frames are under 16 KB). PC: Celeste's harness in C++; the soak's runs
  print their seeds (the game's Quit is in reach: many short runs). E1L1's first shot brings the guard behind the
  door, who kills in about a second. Untested on a device.
- Controls: retro-go's Doom binds A fire, B run/strafe, START use, SELECT next weapon, MENU Doom menu (held:
  retro-go menu), OPTION retro-go options. ByteBoi C is START; C+A/B/Up are virtual SELECT/MENU/OPTION. A virtual
  key only replaces exactly its source keys, hence use on C rather than on a combination.
- Cave Story (`cavestory/`, more-games image, ours, on NXEngine 1.0.0.6 in `cavestory/upstream`: imported as
  released, not a submodule, never edited; GPL v3 against retro-go's GPL v2, README says so): Wolf's layout
  (`tools/patch_cavestory.sh`, patch 56's row and tab: `roms/cavestory`, `stage.dat` its entry). `port/SDL/` stands
  in for SDL 1.2 (`port/sdl.c`: 16-bit RGB565 surfaces, `SDL_DisplayFormat` converts 8-bit sheets to 16-bit, the
  colorkey through the palette; the video surface is `port_framebuffer`; games/common's `rgb565`: frame and shown
  both PSRAM, 150 KB each); `port/files.cpp`'s `fileopen`/`port_path`: relative paths to the data folder with `.`
  and `..` resolved (FatFs has neither; sprites.sif's `data/../endpic/pixel.bmp` crashed esp-emu's title: the PC's
  `--wrap=fopen` refuses such paths now), settings/profiles/resume.dat to `saves/cavestory`, a `.bak` recovered
  before a save is read. Buttons (`port/input.c`): A Z jump, B X fire, C tapped alone Q inventory (sent as C goes up,
  one read per poll round: the game's `while (SDL_PollEvent)` saw a down and up in one poll), C+Left/Right A/S
  weapons, C+Down W map, C+B Escape (pause; on it A, B and C+B send F1, resume: its Escape quits, F2 resets, F3
  options are left off: NXEngine's options menu is unreachable; a retro-go menu, `port_skip_time`, cancels C's
  pending tap: C then Up opened the inventory). The build needs `__INT32_TYPE__=int` (Duke's). Patches: 01 port (nx_main, no debug.txt,
  no extractor, no replays), 02 stack frames, 03 test findings (ASan/UBSan, `-funsigned-char`), 04 audio memory
  (8-bit effects mixed in place; Organya's two one-beat buffers, the mixer only counting the finished ones and
  `org_fill` making the next outside the audio lock under its own `gen_lock`, from games/common's `audio_read`
  reader task via `port/music.cpp`'s `port_audio_read`: in the mixer a beat held the lock 1.4 ms of a PC's CPU, the
  heap step's `mix=` check bounds a mixer call at 500 us; float, 1024 notes a track, drum_gen's overrun; 9.4 MB of
  the PC's heap before), 05 sprite sheets flushed every stage (3 MB
  all), 06 power-safe saves, 07 resume (port_game_loop atop run_tick, a profile behind a build-hash word in
  resume.dat, loaded at the start in LOAD_GAME's place: the player where they were, the stage's objects reset, as
  a load; in progress = GM_NORMAL with
  no script, or the inventory or map with none but the inventory's own (`SP_ARMSITEM`), alive, paused too). Settings are written as they change (no shutdown hook). Memory (esp-emu): 1.40 MB
  of PSRAM free at the title, 1.12 MB at the least, statics 0.8 MB (ID2Lookup 256 KB, song 128 KB); the PC's heap
  1.78 MB at the title, 2.04 MB over twelve stages, 2.72 MB at the credits: tight. Main task 24 KB (10.3 KB left in
  esp-emu). PC: Wolf's harness in C, `console:` (the debug console) and `stage:` steps; the soak hops stages every
  2 min. The data (`tools/make_data.sh`) renders sndcache.pcm/drum.pcm with the plain PC build: CI's smoke job makes
  the zip, the emulator and release jobs take it as an artifact. Untested on a device.

Hardware (ByteBoi 2.x; v1.1 above; from ByteBoi-Library and CircuitMess's anatomy guide): ESP-WROOM-32 (4 MB flash, run in QIO) with
an external Lyontek LY68L6400 PSRAM (64 Mbit, ESP32 maps 4 MB of it; CS GPIO16, CLK GPIO17), ST7789 320x240
(portrait panel in landscape) on SPI2 (SCK 26, MOSI 33, DC 21, RST 27, no CS), backlight GPIO18 active low,
74HC165 buttons (data GPIO4; read order UP, RIGHT, LEFT, DOWN, A, B, C, then an unused input: ByteBoi2Input's
remap; retro-go's bits 15..9), DAC speaker GPIO25 with amplifier shutdown GPIO13 (high = off), battery GPIO36 via
a 4:1 divider (3650-4100 mV = 0-100%). The CircuitMess library draws its games at 160x120 doubled; the panel
itself is 320x240.

## CI and the browser installer

- `.github/workflows/build.yml`: smoke-test job (ubuntu-latest plus `gcc-multilib`, `g++-multilib` for `-m32` and
  `p7zip-full` for Wolf's shareware), firmware job
  (`tools/build.sh` in a digest-pinned `espressif/idf:v5.4.1` container, which lacks `rsync`/`patch` until
  installed), emulator job (`tools/emu_test.sh` on the firmware artifact, same container, plus `unzip`, `zip`, `gcc`,
  `p7zip-full` and the celeste submodule for its data; Cave Story's from the smoke job's `cavestory-data` artifact),
  and on `v*` tags a release job (the only one with `contents: write`: `retro-byteboi.bin` and
  `retro-byteboi-more.bin`, whole images at 0x0, also for updates, `tyrian-data.zip`, `celeste-data.zip`,
  `wolf3d-shareware.zip` and `cavestory-data.zip`) and a GitHub Pages job. Actions are pinned to commit SHAs
  (version in a comment); Dependabot updates them and the retro-go submodule weekly (`.github/dependabot.yml`).
  Duke's shareware is cached (`actions/cache`, keyed on `get_shareware.sh`, which checks the cached files' SHA-256s too): archive.org timed out a run.
  Both jobs were checked in Docker (ubuntu:24.04 amd64; the IDF image); smoke-test numbers match the local run.
- `web/`: ESP Web Tools 10.4.0 from npm, SHA-512 pinned, served from the site. One part, the whole image at 0
  (`web/build.sh` refuses an image without the bootloader's 0xE9 at 0x1000, i.e. the app alone).
  `"new_install_prompt_erase": true`: without it ESP Web Tools erases the whole chip on every install (no Improv
  Serial); erasing is harmless here (saves and retro-go settings are on the SD card, no NVS use without
  networking) but optional. `"new_install_improv_wait_time": 0`: no Improv probe (EWT opened the port, sent
  Improv packets into the running firmware, waited 1.5 s, closed and reopened it before esptool-js's reset, and
  waited up to 10 s after flashing; our firmware has no Improv). Then its flow is espboards.dev's flasher's, the
  same esptool-js steps (115200 baud, classic DTR/RTS reset, compressed `writeFlash`), which was more reliable.
  The page can't back up the stock firmware; README's esptool steps do. The page (and README) tell users to take the
  SD card out to flash: GPIO2 is a strapping pin (serial bootloader only with it low) and the card pulls it high
  (v2.6's SDMMC DAT0, v2.0's SD CS); flashing with a card in failed often on a device.

## Conventions

- GPL v2 (retro-go, PrBoom). WADs are never committed: `wads/` (git-ignored) holds Freedoom 0.13.0 for testing
  (freedoom1.wad, freedoom2.wad; BSD licence; SHA-256 checked against the release's CHECKSUM).
- The ESP32's plain `char` is unsigned, the PC's signed: the PC tests don't see that difference. Both passed rebuilt
  with `-funsigned-char` (Doom's demos to the tic, Duke's `STATE` lines identical); recheck so after engine changes.
