# Retro-ByteBoi

retro-go firmware for the CircuitMess ByteBoi (hardware revisions 1.1, 2.0 and 2.6), centred on Doom: it runs Doom,
Doom II and other Doom WADs, with the WAD files on the SD card. ByteBoi v1.0 isn't supported (another display, and
its buttons and backlight on an I/O expander): on one, the firmware says so and switches off. It is [retro-go](https://github.com/ducalex/retro-go)'s
Doom (PrBoom 2.5.0, `prboom-go`) built for a new ByteBoi target: 320x240 picture, sound effects and music
(OPL emulation) on the ByteBoi's speaker, savegames on the SD card.

retro-go's launcher and emulators come with it, as in retro-go's own ByteBoi target: NES, Game Boy and Game Boy
Color, SNES (slow), Master System, Game Gear, ColecoVision, PC Engine, Atari Lynx and Game & Watch (`retro-core`),
and Mega Drive / Genesis (`gwenesis`). The features below are Doom's; the emulators have retro-go's own (save
states, its menus), not auto-sleep, the battery shutdown or resume.

- **Auto-sleep**: after 5 minutes without input (the screen dims 10 s before) the ByteBoi powers off as its stock
  firmware does: switch it off and on to start again. Off, 1, 5, 15 or 30 minutes in retro-go's options (C + Up),
  "Auto sleep"; Off leaves it running, e.g. the title screen's demos.
- **Battery**: below 15% a red battery blinks in the top-right corner; when it's empty the ByteBoi says so and
  powers off (at boot too). Neither while charging.
- **Resume**: a game in progress when it auto-sleeps or the battery runs out is saved and resumes at the next
  power-on, once, straight into it. Switching off with the power switch cuts power at once, so
  that game isn't saved: use Doom's own save for that.
- **Saves survive power cuts**: switched off while a save is being written, the slot keeps its previous save.

![Freedoom: Phase 2 on the ByteBoi's 320x240 screen](demo.gif)

*The firmware's engine and screen setup, run on a PC (`tools/make_demo.sh`) on Freedoom: Phase 2.*

**Status: not yet tested on a ByteBoi.** The engine, with the firmware's patches, passes a smoke test on a PC
(below). The first runs on the device will tell whether the display orientation and colours,
the buttons, the SD card on each revision and the speaker are configured right; see "First test" below. v1.1
support follows ByteBoi-Library's description of it, with no v1.1 at hand to check against.

## Before flashing: back up the stock firmware

Check it's a ByteBoi 1.1, 2.0 or 2.6 (CircuitMess's stock firmware works on all; this one doesn't start on a v1.0).

This replaces the ByteBoi's launcher and its games. Save the whole flash first, so you can go back:

```shell
esptool.py --chip esp32 -p /dev/ttyUSB0 read_flash 0 0x400000 byteboi-stock.bin    # back up (4 MB)
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 byteboi-stock.bin          # restore later
```

## Flash

The easiest way is the [browser installer](https://dkorunic.github.io/Retro-ByteBoi/) (ESP Web Tools, built on
Espressif's esptool-js; desktop Chrome, Edge or Opera). It flashes the latest release. "Erase device" is
optional: savegames and settings are on the SD card. It can't back up the stock firmware: do that first with
esptool, above.

Every `v*` tag also gets a [release](https://github.com/dkorunic/Retro-ByteBoi/releases) with
`retro-byteboi.bin`, built by CI: the whole flash image (bootloader, partition table, launcher and apps), written
at `0x0`, to install and to update:

```shell
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 retro-byteboi.bin
```

The port is `COMx` on Windows and `/dev/cu.usbserial-...` (or `/dev/cu.wchusbserial...`) on macOS.

## SD card

FAT32. Put the WAD files in `roms/doom/` (create the folders), other systems' ROMs in the launcher's folders
(see [Emulator ROMs](#emulator-roms)):

```
roms/doom/DOOM.WAD        Doom (registered or Ultimate; DOOM1.WAD shareware also works)
roms/doom/DOOM2.WAD       Doom II
roms/doom/...             TNT.WAD, PLUTONIA.WAD, FREEDOOM1.WAD, PWADs (.wad or .zip)
```

After flashing, the ByteBoi starts in retro-go's launcher: its DOOM tab lists them; picking a PWAD then asks for
its IWAD. Later power-ons go straight back to the last game started (the launcher's "Startup" option, "Last game"
by default; "Launcher" starts in the launcher), and quitting it (retro-go's menu) returns to the launcher. Savegames go to `retro-go/saves/doom/`, retro-go's settings to `retro-go/config/`.

### Emulator ROMs

The launcher has a tab per system, listing the files in its folder under `roms/` (subfolders work too):

| Folder       | System                  | Files                     | App          |
|--------------|-------------------------|---------------------------|--------------|
| `roms/nes`   | NES / Famicom           | `.nes .fc .fds .nsf .zip` | `retro-core` |
| `roms/snes`  | Super Nintendo (slow)   | `.smc .sfc .zip`          | `retro-core` |
| `roms/gb`    | Game Boy                | `.gb .gbc .zip`           | `retro-core` |
| `roms/gbc`   | Game Boy Color          | `.gbc .gb .zip`           | `retro-core` |
| `roms/gw`    | Game & Watch            | `.gw` (packed, see below) | `retro-core` |
| `roms/sms`   | Master System, SG-1000  | `.sms .sg .zip`           | `retro-core` |
| `roms/gg`    | Game Gear               | `.gg .zip`                | `retro-core` |
| `roms/md`    | Mega Drive / Genesis    | `.md .gen .bin .zip`      | `gwenesis`   |
| `roms/col`   | ColecoVision            | `.col .rom .zip`          | `retro-core` |
| `roms/pce`   | PC Engine               | `.pce .zip`               | `retro-core` |
| `roms/lnx`   | Atari Lynx              | `.lnx .zip`               | `retro-core` |

- A `.zip` must hold exactly one ROM, and large ROMs may not fit in memory zipped.
- **Game & Watch** is the only system whose ROMs need conversion. Pack the original MAME artwork and ROM with
  [LCD-Game-Shrinker](https://github.com/bzhxx/LCD-Game-Shrinker) into a `.gw` file (DNA64 wrote a
  [tutorial](https://gist.github.com/DNA64/16fed499d6bd4664b78b4c0a9638e4ef)). The other systems take plain ROM
  dumps.
- Optional BIOS files go in `retro-go/bios/`:
  - `gb_bios.bin` and `gbc_bios.bin`: the Game Boy boot screens;
  - `fds_bios.bin`: needed for Famicom Disk System (`.fds`) images.
- Saves and save states go to `retro-go/saves/<system>/`.
- Cover art (optional) goes to `romart/<system>/`.

[retro-go's README](https://github.com/ducalex/retro-go#readme) has more: cover art naming, the Game Boy's SRAM
saves, the emulators' options.

### Finding PWADs

The engine is PrBoom 2.5.0: it plays maps made for vanilla Doom, "limit-removing" ports, Boom and MBF, including
DEHACKED lumps inside the WAD. It doesn't play maps made for ZDoom/GZDoom (UDMF or Hexen-format maps, ACS,
DECORATE, `.pk3`/`.pk7` files), MBF21, UMAPINFO or Eternity. It loads one PWAD at a time and has no `-deh`, so a
mod that ships its DeHackEd patch as a separate `.deh` file won't be complete. Doom's heap lives in the ByteBoi's
4 MB of PSRAM, so very large maps or megawads with many big textures may run out of memory. A WAD's `.txt` file
usually says what it needs ("Advanced engine needed", "Source port"): pick one that says none, Boom or MBF.

- [idgames](https://www.doomworld.com/idgames/levels/) (Doomworld's archive): `doom/` and `doom2/` are mostly
  vanilla and limit-removing maps. `Ports/` holds maps that need a source port: only its Boom/MBF ones work here.
- [wad-archive.com, PrBoom](https://www.wad-archive.com/Category/WADs/Engine/PrBoom): WADs the site tags as
  PrBoom, also by game ([Doom II](https://www.wad-archive.com/Category/WADs/Game/Doom-II/Engine/PrBoom),
  [Doom](https://www.wad-archive.com/Category/WADs/Game/Doom/Engine/PrBoom)). The site sets those tags itself,
  so still check the `.txt` file.
- [archive.org's doom-wads](https://archive.org/download/doom-wads): a mixed collection. Its PWADs and mapsets
  (e.g. SIGIL, Master Levels for Doom II) work. Skip its `.pk3` files: they are ZDoom mods. The commercial
  IWADs in it are still only for people who own the games.

## Controls

| ByteBoi | Doom |
|---|---|
| D-pad | move, turn; menu navigation |
| A | fire; confirm in menus |
| B (hold) | run; with left/right: strafe; back in menus |
| C | use (doors, switches) |
| C + A | next weapon |
| C + B | Doom menu (new game, save, load, options); held: retro-go menu (quit to the launcher, ...) |
| C + Up | retro-go options (volume, brightness, gamma boost, auto sleep) |

C is "use", the most frequent action after firing, so it works while walking; the rarer actions are combinations
with it (pressing C first just "uses" briefly). In the launcher and the emulators the same keys are retro-go's: C
is START, C + A SELECT, C + B MENU (retro-go's menu) and C + Up OPTION.

## First test

Connect `idf.py monitor` (or any serial terminal at 115200) to see retro-go's log. Two `E (gpio): GPIO number error`
lines at every boot are expected: the display has no CS line (`RG_GPIO_LCD_CS` is `GPIO_NUM_NC`), and retro-go's
start-up sets that pin up anyway. Things that may need adjusting in `target/byteboi-2/config.h`, then
`tools/build.sh` again:

- Picture rotated or mirrored: `RG_SCREEN_ROTATION` (try 0-7; v1.1 has its own value); red and blue swapped:
  `RG_SCREEN_RGB_BGR`.
- Wrong or no buttons: the shift-register bit mapping in `RG_GAMEPAD_SERIAL_MAP`.
- No SD card: the revision is read at boot (`byteboi_revision()`, in the log for a v1.x: v1.1 and v2.0 have the SD
  card on SPI, v2.6 on SDMMC).
- No sound: the amplifier enable polarity, `RG_GPIO_SND_AMP_ENABLE_INVERT`.
- Battery percentage off (the serial log's `BATT:` is millivolts at the battery): `RG_BATTERY_CALC_PERCENT`. A
  chip without eFuse ADC calibration logs "No ADC calibration in eFuse": no battery warning or shutdown then.

### Performance

Every second the serial log prints retro-go's statistics, e.g.
`STACK:..., HEAP:..., BUSY:87%, FPS:35 (S:12 R:0+23), BATT:3950`:

- `R:p+f` is the frames shown per second (partial + full screen updates), at most 35: Doom's tic rate, which
  the game itself keeps whatever the frame rate (`S`: tics run without a frame drawn).
- `BUSY` is the Doom task's load: the share of time not spent waiting for the next tic (that wait is mostly
  asleep: the firmware runs FreeRTOS at 1 kHz, not retro-go's 100 Hz, which was too coarse to sleep in). Near 100% with `R`
  under 35 means the frame rate is limited by the CPU, the PSRAM cache or the display's SPI transfer.

## Build

Needs ESP-IDF 5.x (built with v5.4.1; retro-go supports 4.4-5.3 officially), `patch` and `rsync`.

```shell
git clone --recursive <this repo>     # or: git submodule update --init
. ~/esp/esp-idf/export.sh
tools/build.sh                        # -> build/retro-byteboi.bin, the whole flash image
```

- `retro-go/`: git submodule, left untouched. `tools/build.sh` copies it to `build/retro-go/`, adds the
  `target/byteboi-2` target and applies `patches/*.diff` in order without fuzz (a patch that no longer fits
  fails the build), then builds the apps `partitions.csv` lists (`launcher`, `retro-core`, `prboom-go`,
  `gwenesis`) and a bootloader with retro-go's `rg_tool.py` and merges them with `partitions.csv`, each app at its
  partition's offset (the build fails when one outgrows its partition).
- `target/byteboi-2/`: the retro-go target (pins and settings from CircuitMess's ByteBoi-Library).
- `patches/`, each with a header that says why:
  - 01-04: the target's registration, run-time choice of SD interface (SPI or SDMMC), a WAD picker when Doom
    starts without a file (from the time Doom was the only app; the launcher passes one), and the renderer's
    hot functions in internal RAM.
  - 05-09: engine bugs the PC smoke test found, all bad reads: patch headers read misaligned
    from the embedded `prboom.wad`, a flag defined as 1 byte but read as 4, the sky and wall renderers reading
    past their trig tables, the status bar's ammo colour reading past `maxammo` with the fist or chainsaw.
  - 10-12: auto-sleep, the battery warning and shutdown, resume (an immediate save, `G_SaveGameNow`, and a
    record of the WADs; the next boot loads it with `-loadgame`), and the statistics line in the log with a
    meaningful `BUSY`.
  - 13-15: from a review of the device code: the SDMMC lines' internal pull-ups (v2.6's SD data line has no
    external one), a save whose final write to the card failed no longer counts as saved, and the wait for the
    next tic sleeps (with the target's 1 kHz FreeRTOS tick) and is counted as waiting in `BUSY`.
  - 16: savegames survive a power cut while being written: written whole to `<name>.tmp`, the old file kept as
    `<name>.bak` until the new one is in place, and put back from it when needed.
  - 17: the hardware revision, read at boot as ByteBoi-Library does (eFuse; for a v1.x, whether v1.0's I/O
    expander answers on I2C); a v1.0 is refused with a message, in every app.
  - 18: the auto-sleep time as a setting (Off, 1, 5, 15, 30 minutes; 5 by default), as the stock firmware's.
  - 19: with all 8 sound channels busy, a new sound replaces the oldest one, not always channel 0's.
  - 20: from a second review: dimming and undimming the screen no longer stall the game for up to half a second,
    and Doom's argument list has room to spare.
  - 21: from a review of the multi-app firmware: with the launcher's "Startup: Launcher" a game stored at an
    auto-sleep resumes at the next power-on (it waited for a later Doom start, with any WAD); every app releases
    the screen and speaker pins Doom's power-off holds (target config.h); a key held down no longer keeps the
    ByteBoi on after an empty battery's power-off.
  - 22: no battery warning or shutdown in Doom on a v1.1, whose battery reading is an estimate.

PSRAM runs at 80 MHz (the ByteBoi's Lyontek LY68L6400 is 64 Mbit), and the renderer's per-pixel and
per-column code runs from internal RAM rather than through the cache it shares with PSRAM.

## Testing on a PC

The firmware's PrBoom sources (the same patched tree) also build for Linux with `tools/pc_platform.c`, a
platform layer like retro-go's `prboom-go/main/main.c` without display, audio device or real clock: time is
virtual, so runs are the same every time and as fast as the PC allows. 32-bit (`-m32`, needs gcc-multilib), as the
ESP32: structure layouts and pointer sizes as on the device. Both use Freedoom 0.13.0, which
`tools/get_freedoom.sh` downloads into `wads/` (checked against its SHA-256).

```shell
tools/smoke_test.sh    # ~2 minutes: ASan/UBSan, both IWADs, fails on any report
tools/smoke_test.sh wads/freedoom2.wad demo4    # demo mode: one demo (any IWAD's) to its end, sanitized
tools/make_demo.sh     # -> demo.gif (needs Python with Pillow, and gifsicle)
```

The smoke test plays each IWAD's attract loop until every demo has played to its end (11 and 5 minutes of game
time; some of Freedoom's demos are 2- and 3-player co-op recordings), loads every map (36 and 32) for 10 s of
random play, plays DEMO4 in demo mode (`-playdemo`, which Doom II's attract loop skips) checking it ran exactly
the lump's tics, then 4 maps of each at the hardest skill with random input, saving at the start of each map and loading
the save back later: the player's position, angle, health, ammo and the level time must come back, also after a
simulated power cut during the save (between its renames, or mid-write). It also
checks the firmware's resume: a game saved at once after random play, then a fresh start with `-loadgame` (as
the next boot) must be in that game. The device side (timers, backlight, battery, deep sleep, the resume
record on the SD card) isn't covered. A few
PrBoom idioms that touch valid memory are exempted per file in `tools/smoke_test.sh`, with the reasons.

## CI and the browser installer

CI (`.github/workflows/build.yml`) runs the smoke test on every push and pull request, then builds the firmware
with `tools/build.sh` in the `espressif/idf:v5.4.1` image; on `v*` tags it attaches `retro-byteboi.bin` to a release and
deploys the browser installer to GitHub Pages. `web/build.sh <dir> <retro-byteboi.bin> <version>` assembles that
site (the page, the whole image, ESP Web Tools from npm checked against a pinned hash). Pages must be set to
"GitHub Actions" and the `github-pages` environment must allow `v*` tags (by default it only allows the default
branch):

```shell
gh api -X POST repos/dkorunic/Retro-ByteBoi/pages -f build_type=workflow
gh api -X POST repos/dkorunic/Retro-ByteBoi/environments/github-pages/deployment-branch-policies -f name='v*' -f type=tag
```

Dependabot keeps the SHA-pinned actions and the retro-go submodule current; a retro-go update that a patch no
longer fits fails its pull request's CI.

## Not supported

- ByteBoi v1.0: the firmware says so and switches off (the message likely only reaches the serial log, its
  display being wired differently).
- The battery warning and shutdown on a v1.1: its battery percentage (retro-go's indicator) is an estimate from
  ByteBoi-Library's formula for it.
- Multiplayer: the firmware is built without networking.
- retro-go's save states in Doom ("Save state" in its menu says to use Doom's own menu instead; the emulators
  have them). Doom's 8 save slots
  work, and a game in progress resumes after an auto-sleep or an empty battery.
- Resuming after the power switch: it cuts power at once, so the game in progress isn't saved. Save in Doom first,
  or let it auto-sleep.
- Auto-sleep while retro-go's menus are open in Doom: only idle time in the game counts.
- Auto-sleep, the battery warning and shutdown, and resume in the launcher and the emulators: they are Doom's
  (patch 11). There retro-go shows its battery level; switch off with the power switch.
- The battery warning and shutdown on an ESP32 without ADC calibration in eFuse (logged at boot): its reading
  could be off by most of the battery's range. CircuitMess's factory test rejects such ByteBoi 2.x units.

## License

GPL v2 ([LICENSE](LICENSE)), as retro-go and PrBoom. Doom and Doom II WADs are not included: use your own
copies (or [Freedoom](https://freedoom.github.io/)).
