# Retro-ByteBoi

[retro-go](https://github.com/ducalex/retro-go) firmware for the CircuitMess ByteBoi (revisions 1.1, 2.0 and 2.6;
not 1.0), centred on Doom. Two images, each a whole flash; the main one holds:

- **Doom** (PrBoom 2.5.0, retro-go's `prboom-go`): Doom, Doom II, Freedoom and Boom/MBF PWADs, with sound effects
  and OPL music.
- **Duke Nukem 3D** ([Chocolate Duke3D](https://github.com/fabiensanglard/chocolate_duke3D)): shareware or full game.
- **retro-go's launcher and emulators**: NES, Game Boy / Color, Master System, Game Gear
  (`retro-core`) and Mega Drive / Genesis (`gwenesis`). SNES, Lynx, Game & Watch, PC Engine and ColecoVision are left out:
  no room in the 4 MB flash.

The [more-games image](#the-more-games-image) holds native ports in place of the emulators and Duke: OpenTyrian,
Celeste, Wolfenstein 3D, Cave Story and Doom.

Games, ROMs and saves live on the SD card. In every app:

- **Auto-sleep**: after 5 minutes without input (dimmed 10 s before) the ByteBoi powers off as its stock firmware
  does. Off, 1, 5, 15 or 30 minutes: "Auto sleep" in retro-go's options (C + Up).
- **Empty battery**: at 1% or less it powers off. The games (not the launcher and emulators) also blink a battery
  icon at 15%.
- **Resume** (Doom, Duke, Tyrian, Celeste, Wolfenstein 3D, Cave Story): a game in progress at an auto-sleep or
  empty battery is saved and resumes at the next power-on. The power switch cuts power at once: save first.
- **Saves survive power cuts**: a save interrupted by power loss keeps the previous one.

![Freedoom: Phase 1 on the ByteBoi's 320x240 screen](demo.gif)

*The firmware's engine run on a PC: Freedoom: Phase 1, the start of its DEMO1.*

**Status:** runs on ByteBoi hardware: every game and emulator of both images has been played on a device (the
Mega Drive measured on a v2.6). If something is off, [DEVELOPMENT.md](DEVELOPMENT.md#first-test-on-a-device)
lists what to check.

## Install

Back up the stock firmware first (the browser installer can't):

```shell
esptool.py --chip esp32 -p /dev/ttyUSB0 read_flash 0 0x400000 byteboi-stock.bin    # back up (4 MB)
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 byteboi-stock.bin          # restore later
```

Then flash with the [browser installer](https://dkorunic.github.io/Retro-ByteBoi/) (desktop Chrome, Edge or
Opera; "Erase device" is optional), or download `retro-byteboi.bin` from the
[releases](https://github.com/dkorunic/Retro-ByteBoi/releases) and write it at `0x0`, to install or update:

```shell
esptool.py --chip esp32 -p /dev/ttyUSB0 write_flash 0x0 retro-byteboi.bin
```

The port is `COMx` on Windows and `/dev/cu.usbserial-...` on macOS. **Take the SD card out to flash** (either
way): the card pulls GPIO2 high (v2.6's SD data line, v2.0's SD chip select), and the ESP32 enters its serial
bootloader only with GPIO2 low, so with a card in, flashing often fails to connect ("Wrong boot mode detected") or
breaks off.

### The more-games image

`retro-byteboi-more.bin` (releases, and the browser installer's second button) is another whole image for the
same flash, instead of the one above: retro-go's launcher with native game ports in place of the emulators and
Duke Nukem 3D: OpenTyrian, Celeste, Wolfenstein 3D, Cave Story and Doom, which fill the flash. Flash it the same
way (`write_flash 0x0 retro-byteboi-more.bin`); the same SD card works with both images, and switching back is
flashing the other one.

## SD card

FAT32:

```
roms/doom/DOOM.WAD        Doom (registered, Ultimate or shareware DOOM1.WAD)
roms/doom/DOOM2.WAD       Doom II; also TNT.WAD, PLUTONIA.WAD, FREEDOOM1.WAD, PWADs (.wad or .zip)
roms/duke3d/DUKE3D.GRP    Duke Nukem 3D (shareware or full game); DUKE.RTS optional
roms/tyrian/              Tyrian 2.1's files (the releases' tyrian-data.zip; the more-games image)
roms/celeste/             Celeste's graphics, sounds and music (the releases' celeste-data.zip; the more-games image)
roms/wolf3d/              Wolfenstein 3D's files (the releases' wolf3d-shareware.zip, or a full game's; the more-games image)
roms/cavestory/           Cave Story's data (the releases' cavestory-data.zip; the more-games image)
roms/<system>/            emulator ROMs, below
```

The ByteBoi starts in retro-go's launcher, one tab per system. A PWAD asks for its IWAD. Later power-ons go
straight back to the last game (the launcher's "Startup" option); quitting from retro-go's menu returns to the
launcher. Doom's saves go to `retro-go/saves/doom/`, Duke's next to the GRP, Tyrian's to
`retro-go/saves/opentyrian/`, Celeste's resume to `retro-go/saves/celeste/`, Wolfenstein 3D's saves and settings to
`retro-go/saves/wolf3d/`, Cave Story's to `retro-go/saves/cavestory/`, retro-go's settings to `retro-go/config/`.

### Duke Nukem 3D

The 1.3D shareware is freely distributable: `duke3d/tools/get_shareware.sh` downloads it into `duke3d/data/`;
copy `DUKE3D.GRP` and `DUKE.RTS` from there. The full game (1.4 or Atomic Edition) works too
(tried on a PC). The launcher's Duke tab is one line: A starts the game (with several GRPs on the card, the largest:
the full game over the shareware). Sound is mono 11 kHz,
music on Doom's OPL synth with Duke's own instruments. The buttons are the game's default keys (a `DUKE3D.CFG`'s
bindings are ignored). A power-off while a level loads waits up to 15 s, then goes without the resume save.

![Duke Nukem 3D on the ByteBoi's 320x240 screen](duke3d/demo.gif)

*The firmware's game run on a PC: the full game's DEMO1, 320x200 as retro-go shows it.*

### OpenTyrian

The more-games image's shoot-'em-up: [OpenTyrian](https://github.com/opentyrian/opentyrian), the open port of
Tyrian 2.1, which its authors made freeware. Each release attaches `tyrian-data.zip`: unzip it at the card's root
(it holds `roms/tyrian/`; `opentyrian/tools/get_data.sh` then `opentyrian/tools/make_data.sh <dir>` make the same
from the original release). The launcher's Tyrian tab is one line, Tyrian: A starts it. Full game, all four
episodes; sound mono 11 kHz, the game's own OPL music. Saves and settings are the game's own (its Game Menu,
Options). A power-off in a level resumes at the next start at the Game Menu before that level, as after a death in
the game; at the Game Menu, there; after a level's end (its end-of-level screen, the story's text), at the Game Menu
after that level. In December it asks whether to play its Christmas version.

### Celeste

The more-games image's platformer: Celeste Classic, Maddy Thorson's and Noel Berry's PICO-8 game, on
[ccleste](https://github.com/lemon32767/ccleste), its C port (see the licence note below). Each release attaches
`celeste-data.zip`: unzip it at the card's root (it holds `roms/celeste/`; `celeste/tools/make_data.sh <dir>` makes
the same from the submodule, converting its music for the ByteBoi). The launcher's Celeste tab is one line, Celeste:
A starts it. PICO-8's 128x128 screen is scaled to 240x240 in the middle of the display, square pixels (retro-go's
filter starts Off for it: its options change that); sound and music at 22 kHz. A power-off resumes at the next
start where the game was (once; not at the title). No save slots: PICO-8's game has none.

### Wolfenstein 3D

The more-games image's shooter: [Intenseflow](https://github.com/fabiangreffrath/wolf4sdl), a Wolf4SDL port of
id Software's Wolfenstein 3D. Each release attaches `wolf3d-shareware.zip`, the shareware's first episode (id's
1.4 release, freely distributable as shareware: its `VENDOR.DOC` is in the zip): unzip it at the card's root (it
holds `roms/wolf3d/`; `wolf3d/tools/make_data.sh <dir>` makes the same from id's release). A full game's files (the
six-episode `*.WL6`, the three-episode `*.WL3`, Spear of Destiny's `*.SOD` or its demo's `*.SDM`) go in the same
folder, beside the shareware or instead of it. The launcher's Wolfenstein 3D tab is one line: A starts the best
set on the card, `.WL6`, then `.WL3`, `.SOD`, the shareware's `.WL1`, the Spear demo's `.SDM` (only the shareware
was tried). The 320x200 picture fills the screen's width; sound at 22 kHz, the
AdLib music on Doom's OPL synth, the digitized sounds as recorded. The signon screen waits for a key, as the
original. Saves and settings are the game's own (its menu's Save Game, Load Game). A power-off in a level resumes
there at the next start (once, after the signon's key), from the game's menu too; on the intermission after a
level, at the next level's start; from the menu's own submenus and the death screen it goes without (the savegames
stay). A data set may sit in a folder of its own
under `roms/wolf3d/`.

### Cave Story

The more-games image's adventure: Cave Story (Doukutsu Monogatari), Daisuke "Pixel" Amaya's freeware game, on
NXEngine 1.0.0.6, Caitlin Shaw's rewrite of its engine (see the licence note below). Each release attaches
`cavestory-data.zip`: unzip it at the card's root (it holds `roms/cavestory/`: the Aeon Genesis English
translation's data, what NXEngine extracts from its `Doukutsu.exe`, and the sounds rendered ahead;
`cavestory/tools/make_data.sh <dir>` makes the same from the freeware release). The launcher's Cave Story tab is one
line, Cave Story: A starts it. The game's own 320x240 fills the screen; sound and its Organya music at 22 kHz. Saves are
the game's own (its save points, the title's Load). A power-off during play resumes at the next start (once) where
it was, as a load does (the stage's enemies back at their start), from the pause screen, the inventory and the map
too; during a cutscene or a text box it waits up to 15 s for play to come back, then goes without.

### Emulator ROMs

| Folder       | System                  | Files                     |
|--------------|-------------------------|---------------------------|
| `roms/nes`   | NES / Famicom           | `.nes .fc .fds .nsf .zip` |
| `roms/gb`    | Game Boy                | `.gb .gbc .zip`           |
| `roms/gbc`   | Game Boy Color          | `.gbc .gb .zip`           |
| `roms/sms`   | Master System, SG-1000  | `.sms .sg .zip`           |
| `roms/gg`    | Game Gear               | `.gg .zip`                |
| `roms/md`    | Mega Drive / Genesis    | `.md .gen .bin .zip`      |

What to expect on the 320x240 screen and the mono speaker:

| System               | Picture                                                  | Sound                                     | Speed |
|----------------------|----------------------------------------------------------|-------------------------------------------|-------|
| NES / Famicom        | 256x240, 25 of 54 colours; full height                   | 2A03: 2 pulse, triangle, noise, samples   | full (expected) |
| Game Boy             | 160x144, 4 shades; scaled ~1.67x                         | 2 pulse, wave, noise                      | full (expected) |
| Game Boy Color       | 160x144, 56 of 32768 colours; scaled ~1.67x              | as Game Boy                               | full (expected) |
| Master System        | 256x192, 32 of 64 colours; scaled 1.25x, fills the screen | SN76489: 3 square, noise                 | full (expected) |
| Game Gear            | 160x144, 32 of 4096 colours; scaled ~1.67x               | as Master System (stereo played as mono)  | full (expected) |
| Mega Drive / Genesis | 320x224, 61 of 512 colours; 1:1, thin borders top and bottom | YM2612 FM (6 voices) and SN76489 PSG | 85-98% (measured), frames skipped |

The Mega Drive is the best looking and sounding, and the only one that doesn't keep up: most games play close to
full speed, but motion is less smooth (frames are skipped) and busy scenes slow down a little. The others are
lighter (retro-go targets the ESP32 for them) but weren't measured on a ByteBoi. All sound goes through the ESP32's
8-bit DAC: expect a small speaker's, a little noisy.

A `.zip` holds exactly one ROM. Optional BIOS files go in `retro-go/bios/` (`gb_bios.bin`, `gbc_bios.bin`;
`fds_bios.bin` is needed for `.fds`). Saves and save states go to `retro-go/saves/<system>/`, cover art to
`romart/<system>/`. More in [retro-go's README](https://github.com/ducalex/retro-go#readme).

### Finding PWADs

PrBoom 2.5.0 plays vanilla, limit-removing, Boom and MBF maps, including DEHACKED lumps inside the WAD. Not
ZDoom/GZDoom maps (UDMF, Hexen format, ACS, `.pk3`), MBF21, UMAPINFO, or a separate `.deh` file. Very large maps
may run out of the 4 MB of PSRAM. A WAD's `.txt` usually says what it needs: pick none, Boom or MBF. Sources:
[idgames](https://www.doomworld.com/idgames/levels/) (`doom/`, `doom2/`; `Ports/` only for Boom/MBF),
[wad-archive.com's PrBoom tag](https://www.wad-archive.com/Category/WADs/Engine/PrBoom), and
[archive.org's doom-wads](https://archive.org/download/doom-wads) (skip its `.pk3` files).

## Controls

| ByteBoi | Doom | Duke Nukem 3D | OpenTyrian | Celeste | Wolfenstein 3D | Cave Story |
|---|---|---|---|---|---|---|
| D-pad | move, turn; menus | walk, turn; menus | fly; menus | move; aim the dash | move, turn; menus | move, look up; down: interact; menus |
| A | fire; confirm | fire; confirm | fire; confirm | jump; start | fire; confirm, yes | jump; confirm |
| B (hold) | run; with left/right: strafe; back | strafe with left/right, jump with up, crouch with down; back | fire the sidekicks | dash; start | strafe with left/right; back, no | fire; back |
| C | use (doors, switches) | open, use; confirm | rear weapon's mode; confirm | pause | open, use; confirm | tapped alone: inventory |
| C + A | next weapon | next weapon | | | next weapon | next weapon |
| C + Down, C + Left/Right | | use the inventory item, choose it | | | | map; previous, next weapon |
| C + B | game menu; held: retro-go menu (quit, ...) | game menu; held: retro-go menu | game menu, back; held: retro-go menu | held: retro-go menu | game menu, back; held: retro-go menu | pause (A, B or C + B go on); held: retro-go menu |
| C + Up | retro-go options (volume, brightness, auto sleep) | retro-go options | retro-go options | retro-go options | retro-go options | retro-go options |

In the launcher and emulators C is START, C + A SELECT, C + B MENU and C + Up OPTION. Duke's saves are named
after their level (no keyboard).

## Not supported

- ByteBoi v1.0 (another display; buttons on an I/O expander): the firmware switches off at once.
- Multiplayer: built without networking.
- retro-go's save states in Doom, Duke, Tyrian, Celeste, Wolfenstein 3D and Cave Story: use the games' own save
  slots (Celeste: the resume after a power-off).
- Cave Story's pause screen's quit, reset and options keys: retro-go's menu (C + B held) quits; NXEngine's options
  (its music switch, ...) can't be reached.
- Resume in the launcher and emulators: they auto-sleep and power off without saving state (a game's own save
  RAM is written).

## Development

Building, testing on a PC and in an emulator, performance and CI: [DEVELOPMENT.md](DEVELOPMENT.md). What each
patch does: [PATCHES.md](PATCHES.md).

## License

GPL v2 ([LICENSE](LICENSE)), as retro-go, PrBoom, Chocolate Duke3D (whose BUILD engine sources are also under Ken
Silverman's BUILD licence: `duke3d/port/video.c` is derived from them), OpenTyrian (v2 or later) and Intenseflow
(id's Wolfenstein 3D source licence or GPL v2, at the user's choice: GPL v2 here). Doom and Doom II WADs and Duke Nukem 3D's
GRP are not included: use your own copies (or [Freedoom](https://freedoom.github.io/), Duke's shareware). Tyrian
2.1's data was made freeware by its authors (2004; OpenTyrian's own releases include it): not in this
repository, attached to the releases without the DOS tools. Its `license.doc` and `file_id.diz` are the 1995
commercial release's, left in that zip: they say copying is prohibited, which the freeware release superseded.
Wolfenstein 3D's shareware episode is id Software's, distributed as shareware under its `VENDOR.DOC` (in
`wolf3d-shareware.zip`, which repackages the 1.4 release's files unchanged); the full game is not included.
Cave Story is Studio Pixel's freeware (Daisuke Amaya, 2004), its English translation Aeon Genesis's: their files,
extracted for NXEngine, are in `cavestory-data.zip` with the release's `Readme.txt`.

**Cave Story: GPL v3 against GPL v2.** NXEngine (`cavestory/upstream`) is Caitlin Shaw's, under GPL v3. The
`cavestory` app links it with retro-go and our platform code, under GPL v2 with no "or later", and the two
licences can't be met together: no licence permits distributing the app's binary (in the more-games image). It is in this
repository's firmware image and releases regardless, by the maintainer's choice; anyone redistributing it does so
without that permission.

**Celeste: no licence.** Celeste Classic is Maddy Thorson's and Noel Berry's. [ccleste](https://github.com/lemon32767/ccleste),
the C port the `celeste` app is built on (`celeste/upstream`, a submodule), publishes no licence: its author grants
no permission to copy, change or distribute it, and the game's graphics, sounds and music in it (which
`celeste-data.zip` repackages) are the original game's. They are in this repository's firmware image and releases
regardless, by the maintainer's choice; anyone redistributing them does so without a licence from their authors.
