# Development

Building, testing on a PC and in an emulator, the first test on a device, performance, and CI. What each patch
does is in [PATCHES.md](PATCHES.md).

## Build

Needs ESP-IDF 5.x (built with v5.4.1; retro-go supports 4.4-5.3 officially), `patch` and `rsync`.

```shell
git clone --recursive <this repo>     # or: git submodule update --init
. ~/esp/esp-idf/export.sh
tools/build.sh                        # -> build/retro-byteboi.bin and build/retro-byteboi-more.bin, whole flash images (write at 0x0)
```

- `retro-go/`: git submodule, left untouched. `tools/build.sh` copies it to `build/retro-go/`, adds the
  `target/byteboi-2` target and applies `patches/*.diff` in order without fuzz (a patch that no longer fits fails
  the build), adds our `duke3d`, `opentyrian`, `celeste`, `wolf3d` and `cavestory` apps, then builds the apps
  `partitions.csv` and `partitions-more.csv` list (`launcher`, `retro-core`, `prboom-go`, `gwenesis`, `duke3d`;
  `opentyrian`, `celeste`, `wolf3d`, `cavestory`) and a bootloader with retro-go's `rg_tool.py` and merges them with
  `partitions.csv`, each app at its partition's offset (the build fails when one outgrows its partition).
- `chocolate_duke3D/`: git submodule, left untouched; `duke3d/`: the Duke Nukem 3D app, its platform layer
  (`duke3d/port/`) on retro-go (`duke3d/main/main.c`) and `duke3d/patches/*.diff`, applied the same way.
- `opentyrian/upstream/`: git submodule (OpenTyrian), left untouched; `opentyrian/`: the more-games image's
  OpenTyrian app, its platform layer (`opentyrian/port/`: a stand-in for the SDL2 it uses) and
  `opentyrian/patches/*.diff`. `games/common/`: the platform the more-games image's ports share (display, buttons,
  sound task, power management and resume; Duke's `main.c` made generic), a component in the retro-go tree.
- `celeste/upstream/`: git submodule (ccleste, Celeste Classic's C port), left untouched; `celeste/`: the more-games
  image's Celeste app, its platform layer (`celeste/port/`: the PICO-8 calls ccleste makes, in place of its SDL
  front end) and `celeste/patches/*.diff`.
- `wolf3d/upstream/`: git submodule (Intenseflow, Fabian Greffrath's Wolf4SDL), left untouched; `wolf3d/`: the
  more-games image's Wolfenstein 3D app, its platform layer (`wolf3d/port/`: a stand-in for the SDL3 it uses, its
  OPL3 on Doom's DOSBox synth) and `wolf3d/patches/*.diff`.
- `cavestory/upstream/`: NXEngine 1.0.0.6 (Caitlin Shaw's) as released, left untouched (not a submodule: no
  repository of that release exists); `cavestory/`: the more-games image's Cave Story app, its platform layer
  (`cavestory/port/`: a stand-in for the SDL 1.2 it uses, its file opens) and `cavestory/patches/*.diff`.
- `target/byteboi-2/`: the retro-go target (pins and settings from CircuitMess's ByteBoi-Library).

## First test on a device

Connect `idf.py monitor` (or any serial terminal at 115200) to see retro-go's log. Two `E (gpio): GPIO number error`
lines at every boot are expected: the display has no CS line (`RG_GPIO_LCD_CS` is `GPIO_NUM_NC`), and retro-go's
start-up sets that pin up anyway. Things that may need adjusting in `target/byteboi-2/config.h`, then
`tools/build.sh` again:

- Picture rotated or mirrored: `RG_SCREEN_ROTATION` (try 0-7; v1.1 has its own value); red and blue swapped:
  `RG_SCREEN_RGB_BGR` (0 now, as ByteBoi-Library's panel setup works out); a blank or garbled screen:
  `RG_SCREEN_SPI_MODE` (3, as ByteBoi-Library; retro-go's displays use 0).
- Wrong or no buttons: the shift-register bit mapping in `RG_GAMEPAD_SERIAL_MAP`.
- No SD card: the revision is read at boot (`byteboi_revision()`, in the log for a v1.x: v1.1 and v2.0 have the SD
  card on SPI, v2.6 on SDMMC).
- No sound: the amplifier enable polarity, `RG_GPIO_SND_AMP_ENABLE_INVERT`.
- Battery percentage off (the serial log's `BATT:` is millivolts at the battery): `byteboi_battery_mv` (patch 32)
  and `RG_BATTERY_CALC_PERCENT`. The log's "Battery:" line at start-up says which of ByteBoi-Library's readings is
  used (eFuse-calibrated, or its fit to the ADC counts without calibration or on a v1.1).

## Performance

PSRAM runs at 80 MHz (the ByteBoi's Lyontek LY68L6400 is 64 Mbit), the renderer's per-pixel and per-column code
runs from internal RAM rather than through the cache it shares with PSRAM, and a frame goes out over SPI while
the next one is drawn (patch 34; Duke Nukem 3D likewise). Every second the serial log prints retro-go's
statistics, e.g. `STACK:..., HEAP:..., BUSY:87%, FPS:35 (S:12 R:0+23), BATT:3950`:

- `R:p+f` is the frames shown per second (partial + full screen updates), at most 35: Doom's tic rate, which the
  game itself keeps whatever the frame rate (`S`: tics run without a frame drawn).
- `BUSY` is the Doom task's load: the share of time not spent waiting for the next tic (that wait is mostly
  asleep: the firmware runs FreeRTOS at 1 kHz, not retro-go's 100 Hz). Near 100% with `R` under 35 means the
  frame rate is limited by the CPU, the PSRAM cache or the display's SPI transfer.
- In Duke Nukem 3D, `FPS` is the frames drawn per second and `BUSY` always near 100% (the game draws the next
  frame at once); `STACK` is the game's own headroom, of 40 KB.

None of this has been measured on a device yet.

## Testing on a PC

The firmware's PrBoom sources (the same patched tree) also build for Linux with `tools/pc_platform.c`, a platform
layer like retro-go's `prboom-go/main/main.c` without display, audio device or real clock: time is virtual, so
runs are the same every time and as fast as the PC allows. 32-bit (`-m32`, needs gcc-multilib), as the ESP32:
structure layouts and pointer sizes as on the device. Doom's tests use Freedoom 0.13.0, which
`tools/get_freedoom.sh` downloads into `wads/` (checked against its SHA-256).

```shell
tools/smoke_test.sh                             # ~13 minutes: ASan/UBSan, both IWADs, fails on any report
tools/smoke_test.sh wads/freedoom2.wad demo4    # demo mode: one demo (any IWAD's) to its end, sanitized
tools/make_demo.sh                              # -> demo.gif: Freedoom 1's DEMO1 (needs Pillow and gifsicle)
duke3d/tools/get_shareware.sh                   # Duke Nukem 3D shareware into duke3d/data/
duke3d/tools/smoke_test.sh                      # ~9 minutes: Duke Nukem 3D under ASan/UBSan
duke3d/tools/make_demo.sh <grp>                 # -> duke3d/demo.gif: the full game's DEMO1 (cmake, Pillow, gifsicle)
opentyrian/tools/get_data.sh                    # Tyrian 2.1 (freeware) into opentyrian/data/
opentyrian/tools/smoke_test.sh                  # ~2 minutes: OpenTyrian under ASan/UBSan
opentyrian/tools/make_data.sh <dir>             # -> <dir>/tyrian-data.zip: roms/tyrian for the SD card (zip)
opentyrian/tools/make_launcher_images.py        # redraws opentyrian/launcher/*.png, the Tyrian tab (Pillow, DejaVu)
celeste/tools/make_data.sh <dir>                # -> <dir>/roms/celeste and <dir>/celeste-data.zip (music converted)
celeste/tools/smoke_test.sh                     # under a minute: Celeste under ASan/UBSan
celeste/tools/make_launcher_images.py           # redraws celeste/launcher/*.png, the Celeste tab (Pillow, DejaVu)
wolf3d/tools/make_data.sh <dir>                 # -> <dir>/roms/wolf3d and <dir>/wolf3d-shareware.zip (id's 1.4 shareware; curl, 7z)
wolf3d/tools/smoke_test.sh                      # ~8 minutes: Wolfenstein 3D under ASan/UBSan (g++-multilib)
wolf3d/tools/make_launcher_images.py            # redraws wolf3d/launcher/*.png, the Wolfenstein 3D tab (Pillow, DejaVu)
cavestory/tools/make_data.sh <dir>              # -> <dir>/roms/cavestory and <dir>/cavestory-data.zip (the freeware; curl, cmake, g++-multilib)
cavestory/tools/smoke_test.sh                   # ~6 minutes: Cave Story under ASan/UBSan (g++-multilib)
cavestory/tools/make_launcher_images.py         # redraws cavestory/launcher/*.png, the Cave Story tab (Pillow, DejaVu)
```

Doom's smoke test plays each IWAD's attract loop until every demo has played to its end (11 and 5 minutes of
game time; some of Freedoom's demos are 2- and 3-player co-op recordings), loads every map (36 and 32) for 10 s of
random play, plays DEMO4 in demo mode (`-playdemo`, which Doom II's attract loop skips) checking it ran exactly
the lump's tics, then 4 maps of each at the hardest skill with random input, saving at the start of each map and
loading the save back later: the player's position, angle, health, ammo and the level time must come back, also
after a simulated power cut during the save (between its renames, or mid-write). It also checks the firmware's
resume: a game saved at once after random play, then a fresh start with `-loadgame` (as the next boot) must be in
that game. The device side (timers, backlight, battery, deep sleep, the resume record on the SD card) isn't
covered. A few PrBoom idioms that touch valid memory are exempted per file in `tools/smoke_test.sh`, with the
reasons.

Duke Nukem 3D's smoke test builds the app's game sources and `duke3d/port/` on `duke3d/tools/pc/pc_platform.c`
(the same virtual clock, scripted buttons) and plays the shareware: title, a new game, walking, firing, jumping,
the inventory keys, a save from the menu, moving on, and loading it back to the saved position and ammo, with
sound and music mixed. Then the power-off: the game saved for resume, the next run resuming into it, and a second
power-off in that run (without the menu's save first); a save cut by power both ways (between its renames, or
mid-write) coming back as the one before; a resume record of another GRP left alone; and a quit from the game's
menu writing its settings once, whole. The engine's idioms on valid memory are in `duke3d/tools/ubsan.supp`, with
the reasons.

OpenTyrian's smoke test likewise (`opentyrian/tools/pc/pc_platform.c`, Tyrian 2.1's data): first that no function's
stack frame is over 16 KB (GCC's `-fstack-usage`: the device's main task has 24 KB, the PC's 8 MB would never show
it) and that the OPL synthesizer plays high notes with vibrato at the port's 11 kHz under UBSan
(`opentyrian/tools/opl_test.c`); then the title and its music, a held button selecting once, a new game into the
first level (moving, firing, its menu), a save from the Game Menu loaded back from the title, the save after both
power cuts, and the power-off: in a level, resumed once at the next start (at the Game Menu before it, as after a
death), at the Game Menu resumed there, after a level's end (the harness's `complete` step; on the end-of-level
screen as it draws and as it waits for a key) resumed at the Game Menu after that level, at the title nothing.

Celeste's smoke test likewise (`celeste/tools/pc/pc_platform.c`, the data `celeste/tools/make_data.sh` writes into
`build/celeste-data`): the stack frames, the title and its music, the title without a sound and a music file (it
goes on, naming them), a slow card (every read 50 ms: the frames stay on time, the music's reads being the sound
task's), a fade out heard for its whole 500 ms, then silent with no more reads, a button held from the title into the first room, moving, jumping and dashing with the dash's sound, the
pause, C left held from C+B, the power-off resumed once with the very frame it showed (none at the title), a resume
file of another build refused, both power cuts on it, and a power-off with the music off resumed without the
title's music.

Wolfenstein 3D's smoke test likewise (`wolf3d/tools/pc/pc_platform.c`, the shareware `wolf3d/tools/make_data.sh`
writes into `build/wolf3d-data`; C++ built 32-bit, so `g++-multilib`): the stack frames, the title past the
signon's key and its music, no data (upstream's message), the attract demo and the memory it uses, the shareware
picked beside an incomplete second set, a new game walked and fired in, the PC speaker's sounds, the settings left alone by a start that fails (the harness
writes them at every exit, as the device's shutdown), the menu kept open
by C left held from C+B, C held into the level opening no door, the next weapon, a save loaded back, both power cuts
on it, no Save Game after a lost game, the power-off resumed once (none at the title), one with the menu open resumed too, one on
the intermission (the harness's `complete` step ends the level) resumed at the next level's start, and resume files of another
build or another data set refused.

Cave Story's smoke test likewise (`cavestory/tools/pc/pc_platform.c`, the data `cavestory/tools/make_data.sh`
writes into `build/cavestory-data`; built 32-bit): the stack frames, the title and its music, no data, Start
Point's door to First Cave and a star room's blocks drawn in their colours, the memory in use after twelve stages
(under 2.5 MB: the ByteBoi has 4 MB of PSRAM) with no mixer call over 500 us of CPU (Organya's beats are made
outside it), jumping and firing, C's combinations (next weapon, the inventory; none after C then Right or C then Up), C
left held from C+B, a save loaded back, both power cuts on it, the power-off resumed once (none at the title), one
from the pause screen, ones from the inventory and the map, and resume files of another build or cut short refused. Its fopen refuses a path with a `.`
or `..` component, as the device's FatFs can't open one. The soak also takes the player to a random stage every 2
minutes of play (random buttons never leave the first room).

The smoke tests end with a soak: 2 hours of game time (`SOAK_MINUTES`; Doom's for each IWAD) of the ByteBoi's
buttons pressed at random, menus included, with a random map and skill every 2 minutes in Doom. A run that quits
from the game's own menu ends early; the next run starts with the time that is left. The seed is printed, and
`SOAK_SEED=<n>` repeats a run (Wolfenstein 3D's prints each run's seed). On the virtual clock that is about 12
minutes of a PC for Doom's two IWADs, 8 for Duke, 1 for Tyrian, under 1 for Celeste, 8 for
Wolfenstein 3D and 6 for Cave Story.
`tools/soak_forever.sh` runs both smoke tests again and again on new seeds for as long as you leave it: Duke one
run at a time, with `DOOM_WORKERS` (4) Doom loops alongside. A loop stops at its first failure and keeps that run's
log; `build/soak/summary` has a line per run and the `SOAK_SEED` that repeats a failure.

The demo GIFs are 20 s each: all of Doom's DEMO1 (203 s) makes a 110 MB GIF, over GitHub's 100 MB file limit.
Duke's comes from the full game (Plutonium Pak 1.4 or Atomic Edition): the shareware's demos are in the original
1.3 format, which the engine refuses.

## Testing in an emulator

`tools/emu_test.sh` boots the built images (`build/retro-byteboi.bin`, `build/retro-byteboi-more.bin`) in
[esp-emu](https://github.com/espressif/esp-emulator), Espressif's ESP32 emulator: the chip's ROM, the bootloader
and the apps as flashed, with an SD card image. Three runs on the main image, each as another revision (its eFuses): the launcher as
a v1.1 (SD card on SPI), Doom on Freedoom as a v2.6 (SDMMC) playing its title demo, Duke Nukem 3D's shareware as a
v2.0 (SPI) up to its title and music; and ten on the more-games image: its launcher as a v2.6 with a card last
used with the main image (its `boot.json` naming Duke, which isn't there: the launcher must stay up, without Duke's
tab, with Tyrian's), OpenTyrian with Tyrian's data as a v2.6 up to its title, music and then its demo (a level: the
run is 150 s longer, the title waits 30 s), OpenTyrian without its data as a v2.0 (it says so), Celeste with its
data as a v2.0 up to its title and music, Celeste without its data as a v2.6, Wolfenstein 3D's shareware (in a folder of its own) as a v2.0
up to its signon (which waits for a key), Wolfenstein 3D without its data as a v2.6, Cave Story with its data as
a v2.0 through its intro to the title and its music (NXEngine's error lines fail it), Cave Story without its data as
a v2.6, and Doom from that image's partition as a v2.0; the more-games launcher run also opens on Wolfenstein 3D's
tab, whose 10 files must make one entry. Every card's `retro-go/cache/clock.bin` sets mid-June (esp-emu's clock has the host's
date, and December would stop Tyrian at its Christmas question). A run fails on a crash, a reboot, an error in the log, a missing step, or
less than 2 KB of the game's stack left (768 bytes for the other tasks). It runs in an ESP-IDF shell:

```shell
tools/get_esp_emu.sh    # esp-emu 1.5.0 into build/esp-emu (Linux x86_64, SHA-256 checked)
tools/emu_test.sh       # ~16 minutes; needs the WAD, the GRP, Tyrian's, Celeste's, Wolfenstein 3D's and Cave Story's data above; ONLY="<run> ..." for some
```

The emulator doesn't model the timing of the ESP32's caches, flash or SPI bus, so its frame rates say nothing
about the device's; the screen, the buttons and the speaker aren't emulated either.

## CI and the browser installer

CI (`.github/workflows/build.yml`) runs the smoke tests (Doom's, Duke's, Tyrian's, Celeste's, Wolfenstein 3D's, Cave Story's) on every push and pull request,
then builds the firmware with `tools/build.sh` in the `espressif/idf:v5.4.1` image and boots it in the emulator
(`tools/emu_test.sh`); on `v*` tags it attaches `retro-byteboi.bin`, `retro-byteboi-more.bin` and
`tyrian-data.zip` (`opentyrian/tools/make_data.sh`), `celeste-data.zip` (`celeste/tools/make_data.sh`) and
`wolf3d-shareware.zip` (`wolf3d/tools/make_data.sh`) and `cavestory-data.zip` (`cavestory/tools/make_data.sh`, run by
the smoke test: it renders the sounds with the 32-bit PC build, which the IDF image can't, so the emulator and
release jobs take its zip as an artifact) to a release and deploys the browser
installer to GitHub Pages. `web/build.sh <dir> <retro-byteboi.bin> <retro-byteboi-more.bin> <version>` assembles
that site (the page, both whole images with a manifest each, ESP Web Tools
from npm checked against a pinned hash). Pages must be set to "GitHub Actions" and the `github-pages` environment
must allow `v*` tags (by default it only allows the default branch):

```shell
gh api -X POST repos/dkorunic/Retro-ByteBoi/pages -f build_type=workflow
gh api -X POST repos/dkorunic/Retro-ByteBoi/environments/github-pages/deployment-branch-policies -f name='v*' -f type=tag
```

Dependabot keeps the SHA-pinned actions and the retro-go submodule current; a retro-go update that a patch no
longer fits fails its pull request's CI. Duke's shareware is cached between runs (`actions/cache`, keyed on
`get_shareware.sh`, which holds its SHA-256s and checks a cached copy too): archive.org timed out a run.
