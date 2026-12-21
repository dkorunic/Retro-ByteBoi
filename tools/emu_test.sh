#!/bin/sh
# Boots the firmware image (build/retro-byteboi.bin) in Espressif's ESP32 emulator, esp-emu
# (https://github.com/espressif/esp-emulator), headless: the real ROM, our bootloader, the apps as flashed. What the
# PC smoke tests can't see: the device code (retro-go's drivers, SD card, PSRAM, the revision check), the ESP32's
# own faults, and the stack the real binary uses. The runs, each on a revision:
#   launcher       v1.1 (blank eFuses: the I2C probe), SD on SPI; on Duke's tab (launcher.json), its one line the
#                  largest of two DUKE3D.GRPs (patch 57: the shareware in a subfolder, a 1 KB one at the root)
#   doom           v2.6 (eFuse revision 2), SD on SDMMC: Freedoom's title demo
#   duke3d         v2.0 (eFuse revision 1), SD on SPI: the shareware's title and music
# and the more-games image (build/retro-byteboi-more.bin):
#   more-launcher  v2.6, SDMMC, a card last used with the main image (boot.json naming duke3d, absent here): the
#                  launcher must come up and stay up, with Tyrian's tab, without Duke's; on Wolfenstein 3D's tab
#                  (launcher.json), the shareware's 10 files one entry (VSWAP.WL1: patch 55's whole names), its one
#                  line the shareware in a subfolder over an empty VSWAP.SDM at the root (patch 57's set order)
#   more-tyrian    v2.6, SDMMC: OpenTyrian (ota_1) with Tyrian 2.1's data: its title, music, then its demo (a level)
#   more-tyrian-nodata  v2.0, SPI: OpenTyrian without its data: says so (an alert; OK goes back to the launcher)
#   more-celeste   v2.0, SPI: Celeste (ota_2) with its data (celeste/tools/make_data.sh's): its title and music
#   more-celeste-nodata  v2.6, SDMMC: Celeste without its data: says so
#   more-wolf3d    v2.0, SPI: Wolfenstein 3D (ota_3) with the shareware (wolf3d/tools/make_data.sh's) in a subfolder: its signon
#                  (its "Press a key" waits: esp-emu has no buttons)
#   more-wolf3d-nodata  v2.6, SDMMC: Wolfenstein 3D without its data: says so
#   more-cavestory v2.0, SPI: Cave Story (ota_4) with its data (cavestory/tools/make_data.sh's): its intro and music
#   more-cavestory-nodata  v2.6, SDMMC: Cave Story without its data: says so
#   more-doom      v2.0, SPI: Doom from its partition there (ota_5)
# A run fails on a panic, a reboot, an ESP-IDF or retro-go error, a missing milestone, less than MIN_STACK bytes of
# the main task's stack left or less than MIN_TASK_STACK of another task's (retro-go's STATS line: STACK, TASKS). Not covered: timing (no cache or SPI timing is emulated, so
# frame rates mean nothing), the display, the buttons and the DAC (not emulated: no part for them yet).
#   tools/emu_test.sh [seconds per game run, 90]    (an ESP-IDF shell: fatfsgen.py makes the SD images)
# Needs esp-emu (tools/get_esp_emu.sh: build/esp-emu; or ESP_EMU=<path>, or in PATH), wads/freedoom1.wad
# (tools/get_freedoom.sh), duke3d/data/DUKE3D.GRP (duke3d/tools/get_shareware.sh), opentyrian/data
# (opentyrian/tools/get_data.sh), build/celeste-data (celeste/tools/make_data.sh build/celeste-data),
# build/wolf3d-data (wolf3d/tools/make_data.sh build/wolf3d-data) and build/cavestory-data
# (cavestory/tools/make_data.sh build/cavestory-data).
# MIN_STACK=<bytes> and MIN_TASK_STACK=<bytes> change the stack limits; ONLY="<run>
# ..." runs only those, KEEP=<dir> keeps their logs there. The timeouts are the host's time: a slow host gets less of the game in.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SECONDS_PER_GAME=${1:-90}
MIN_STACK=${MIN_STACK:-2048}
MIN_TASK_STACK=${MIN_TASK_STACK:-768}
EMU=${ESP_EMU:-esp-emu}
[ -n "$ESP_EMU" ] || [ ! -x "$ROOT/build/esp-emu/esp-emu" ] || EMU="$ROOT/build/esp-emu/esp-emu"
IMAGE="$ROOT/build/retro-byteboi.bin"
MORE_IMAGE="$ROOT/build/retro-byteboi-more.bin"
command -v "$EMU" >/dev/null || { echo "esp-emu not found: tools/get_esp_emu.sh, or set ESP_EMU" >&2; exit 1; }
[ -n "$IDF_PATH" ] || { echo "run from an ESP-IDF shell (fatfsgen.py): . ~/esp/esp-idf/export.sh" >&2; exit 1; }
for f in "$IMAGE" "$MORE_IMAGE" "$ROOT/wads/freedoom1.wad" "$ROOT/duke3d/data/DUKE3D.GRP" "$ROOT/opentyrian/data/tyrian1.lvl" \
	"$ROOT/build/celeste-data/roms/celeste/gfx.bmp" "$ROOT/build/wolf3d-data/roms/wolf3d/VSWAP.WL1" \
	"$ROOT/build/cavestory-data/roms/cavestory/stage.dat"; do
	[ -f "$f" ] || { echo "missing $f (tools/build.sh, tools/get_freedoom.sh, duke3d/tools/get_shareware.sh, opentyrian/tools/get_data.sh, celeste/tools/make_data.sh build/celeste-data, wolf3d/tools/make_data.sh build/wolf3d-data, cavestory/tools/make_data.sh build/cavestory-data)" >&2; exit 1; }
done
TMP=$(mktemp -d)
trap '[ -n "$KEEP" ] && cp "$TMP"/*.log "$KEEP"/; rm -rf "$TMP"' EXIT

# prep <name> <image> <ota index or -> <eFuse revision or -> <boot.json app> <boot.json file, or a directory's files>
# [<the boot file there>]: the image booting that app
# (otadata: IDF's esp_ota_select_entry_t, seq = index + 1, CRC-32 of seq), an eFuse file stating the ByteBoi revision
# (BLK3 word 0, as ByteBoi-Library's initVer reads it; BLK0 as esp-emu's tools/make-efuse.py writes ESP32 v3.0 with
# its default MAC and ADC reference), an SD card with the game and retro-go's boot.json naming it
prep() {
	name=$1 image=$2
	shift
	python3 -I - "$image" "$TMP/$name.bin" "$2" "$TMP/$name.efuse" "$3" <<'EOF'
import binascii, struct, sys
image, out, ota, efuse, revision = sys.argv[1:]
img = bytearray(open(image, 'rb').read())
if ota != '-':
    seq = int(ota) + 1
    img[0xd000:0xf000] = b'\xff' * 0x2000
    img[0xd000:0xd020] = struct.pack('<I20sII', seq, b'\xff' * 20, 0xFFFFFFFF,
                                     binascii.crc32(struct.pack('<I', seq), 0xFFFFFFFF) & 0xFFFFFFFF)
open(out, 'wb').write(img)
if revision != '-':
    words = [0, 0xc4000001, 0xbe240a, 0x8000, 0x1035, 0x100000, 0] + [0] * 24
    words[23] = int(revision)
    open(efuse, 'wb').write(struct.pack('<31I', *words))
EOF
	mkdir -p "$TMP/$name.sd/retro-go/config" "$TMP/$name.sd/retro-go/cache"
	# retro-go's clock (rg_system_load_time; esp-emu's RTC has the host's date): mid-June 2026, runs that don't depend
	# on the day (December: Tyrian's Christmas prompt waits for a key)
	python3 -I -c 'import struct, sys; open(sys.argv[1], "wb").write(struct.pack("<q", 1781524800))' \
		"$TMP/$name.sd/retro-go/cache/clock.bin"
	if [ -n "$5" ]; then
		mkdir -p "$TMP/$name.sd/roms/$4"
		if [ -d "$5" ]; then cp "$5"/* "$TMP/$name.sd/roms/$4/"; else cp "$5" "$TMP/$name.sd/roms/$4/"; fi
		printf '{"BootName":"%s","BootArgs":"/sd/roms/%s/%s","BootFlags":0}\n' "$4" "$4" "${6:-$(basename "$5")}" \
			>"$TMP/$name.sd/retro-go/config/boot.json"
	fi
	# fatfsgen counts a cluster per sector: under 65525 sectors for FAT16 (33 MB, Freedoom's 28.8 MB fits); the
	# card a multiple of 512 KiB, as esp-emu wants
	python3 "$IDF_PATH/components/fatfs/fatfsgen.py" "$TMP/$name.sd" --output_file "$TMP/$name.img" \
		--partition_size 33000960 --sector_size 512 --long_name_support --fat_type 16 >/dev/null
	truncate -s 33554432 "$TMP/$name.img"
}

FAILED=0
# run <name> <seconds> <SD option> <milestone regex>...: one emulator run, its log checked; a milestone starting with
# ! is a regex the log must not match
run() {
	name=$1 secs=$2 sd=$3
	[ -z "$ONLY" ] || case " $ONLY " in *" $name "*) ;; *) return 0 ;; esac
	shift 3
	efuse=
	[ ! -f "$TMP/$name.efuse" ] || efuse="--efuse $TMP/$name.efuse"
	"$EMU" --chip esp32 --firmware "$TMP/$name.bin" $efuse --net user,restrict=yes --sd "$TMP/$name.img,$sd" \
		--timeout "${secs}s" >"$TMP/$name.log" 2>&1 || true
	log="$TMP/$name.log"
	problems=
	# The display has no CS line: retro-go's start-up setting it up gives these two lines at every boot (README)
	errors=$(grep -E 'Guru Meditation|abort\(\) was called|Stack canary|stack overflow|assert failed|Backtrace:|^E \(|\[0;31mE \(|\[error\]' "$log" |
		grep -v 'gpio_set_direction(308): GPIO number error\|gpio_set_level(238): GPIO output gpio_num error' || true)
	[ -z "$errors" ] || problems="$problems\n  errors:\n$(echo "$errors" | head -10 | sed 's/^/    /')"
	boots=$(grep -c '^rst:' "$log" || true)
	[ "$boots" = 1 ] || problems="$problems\n  $boots boots (a reset or a boot loop)"
	for milestone in "$@"; do
		case $milestone in
		!*) ! grep -qE "${milestone#!}" "$log" || problems="$problems\n  logged: ${milestone#!}" ;;
		*) grep -qE "$milestone" "$log" || problems="$problems\n  never logged: $milestone" ;;
		esac
	done
	stack=$(grep -o 'STACK:[0-9]*' "$log" | cut -d: -f2 | sort -n | head -1)
	if [ -z "$stack" ]; then
		problems="$problems\n  no STATS line"
	elif [ "$stack" -lt $MIN_STACK ]; then
		problems="$problems\n  main task stack: $stack bytes left at the least (under $MIN_STACK)"
	fi
	# The other tasks' least, with its name (patch 43): TASKS:<name>=<bytes>, the least over the run so far
	task=$(grep -o 'TASKS:[^=,]*=[0-9-]*' "$log" | cut -d: -f2 | sort -t= -k2 -n | head -1)
	if [ -z "$task" ]; then
		problems="$problems\n  no TASKS in the STATS lines"
	elif [ "${task#*=}" -lt $MIN_TASK_STACK ]; then
		problems="$problems\n  task $task bytes of stack left at the least (under $MIN_TASK_STACK)"
	fi
	if [ -n "$problems" ]; then
		printf "FAIL %s:%b\n" "$name" "$problems" >&2
		grep -v '^\s*$' "$log" | tail -15 | sed 's/^/    | /' >&2
		FAILED=1
	else
		echo "ok   $name: main task stack ${stack} bytes left at the least, other tasks' least ${task}"
	fi
}

# Duke's tab open (its index: the main image's tabs, NES to Mega Drive, Doom, Duke): the shareware in a subfolder
# and a 1 KB DUKE3D.GRP at the root, the one line the larger
mkdir -p "$TMP/launcher.sd/roms/duke3d/shareware" "$TMP/launcher.sd/retro-go/config"
cp "$ROOT/duke3d/data/DUKE3D.GRP" "$TMP/launcher.sd/roms/duke3d/shareware/"
head -c 1024 "$ROOT/duke3d/data/DUKE3D.GRP" >"$TMP/launcher.sd/roms/duke3d/DUKE3D.GRP"
echo '{"SelectedTab": 7, "StartScreen": 2}' >"$TMP/launcher.sd/retro-go/config/launcher.json"
prep launcher "$IMAGE" - - "" ""
prep doom "$IMAGE" 2 2 doom "$ROOT/wads/freedoom1.wad"
prep duke3d "$IMAGE" 4 1 duke3d "$ROOT/duke3d/data/DUKE3D.GRP"
# A main image's card, Duke last; Wolfenstein 3D's tab open in the list (StartScreen 2: a tab's files are scanned
# when it opens; its index: the more image's tabs, Doom, Tyrian, Celeste, Wolfenstein 3D), the shareware in a
# subfolder and an empty VSWAP.SDM (the Spear demo's, last in the set order) at the root
mkdir -p "$TMP/more-launcher.sd/roms/wolf3d/shareware" "$TMP/more-launcher.sd/retro-go/config"
cp "$ROOT"/build/wolf3d-data/roms/wolf3d/* "$TMP/more-launcher.sd/roms/wolf3d/shareware/"
: >"$TMP/more-launcher.sd/roms/wolf3d/VSWAP.SDM"
echo '{"SelectedTab": 3, "StartScreen": 2}' >"$TMP/more-launcher.sd/retro-go/config/launcher.json"
prep more-launcher "$MORE_IMAGE" - 2 duke3d "$ROOT/duke3d/data/DUKE3D.GRP"
prep more-tyrian "$MORE_IMAGE" 1 2 tyrian "$ROOT/opentyrian/data" tyrian.exe
prep more-tyrian-nodata "$MORE_IMAGE" 1 1 "" ""
prep more-celeste "$MORE_IMAGE" 2 1 celeste "$ROOT/build/celeste-data/roms/celeste" celeste.p8
prep more-celeste-nodata "$MORE_IMAGE" 2 2 "" ""
# The shareware in a folder of its own, as a set copied whole (the launcher lists subfolders' files): data there
mkdir -p "$TMP/more-wolf3d.sd/roms/wolf3d/shareware" "$TMP/more-wolf3d.sd/retro-go/config"
cp "$ROOT"/build/wolf3d-data/roms/wolf3d/* "$TMP/more-wolf3d.sd/roms/wolf3d/shareware/"
echo '{"BootName":"wolf3d","BootArgs":"/sd/roms/wolf3d/shareware/VSWAP.WL1","BootFlags":0}' \
	>"$TMP/more-wolf3d.sd/retro-go/config/boot.json"
prep more-wolf3d "$MORE_IMAGE" 3 1 "" ""
prep more-wolf3d-nodata "$MORE_IMAGE" 3 2 "" ""
# Cave Story's data has folders (prep copies files): copied whole, boot.json naming its entry
mkdir -p "$TMP/more-cavestory.sd/roms" "$TMP/more-cavestory.sd/retro-go/config"
cp -r "$ROOT/build/cavestory-data/roms/cavestory" "$TMP/more-cavestory.sd/roms/"
echo '{"BootName":"cavestory","BootArgs":"/sd/roms/cavestory/stage.dat","BootFlags":0}' \
	>"$TMP/more-cavestory.sd/retro-go/config/boot.json"
prep more-cavestory "$MORE_IMAGE" 4 1 "" ""
prep more-cavestory-nodata "$MORE_IMAGE" 4 2 "" ""
prep more-doom "$MORE_IMAGE" 5 1 doom "$ROOT/wads/freedoom1.wad"
run launcher 15 cs=2 'I/O expander absent: v1\.1' 'using SDSPI' 'Storage mounted' "Tab 'duke3d' added at index 7" "One game 'duke3d': .*/duke3d/shareware/(DUKE3D\.GRP|duke3d\.grp)" "!Tab 'tyrian' added" "!Tab 'celeste' added" "!Tab 'wolf3d' added" "!Tab 'cavestory' added"
run doom "$SECONDS_PER_GAME" slot=1 'using SDMMC' 'IWAD found' 'G_DoPlayDemo'
run duke3d "$SECONDS_PER_GAME" cs=2 'using SDSPI' 'GRP identified as' 'Music: '
run more-launcher 15 slot=1 'using SDMMC' 'Storage mounted' "Tab 'doom' added" "Tab 'tyrian' added" "Tab 'celeste' added" "!Tab 'duke3d' added" '!Switching to app' \
	"Tab 'wolf3d' added at index 3" "Application 'wolf3d': 3 entries" "One game 'wolf3d': .*/wolf3d/shareware/(VSWAP\.WL1|vswap\.wl1)" \
	"Tab 'cavestory' added"
# 150 s more than the others: the title waits 30 s of the game's time (slow here: ~10 FPS with sound) for its demo, a
# level (JE_loadMap: its 76 KB frame before patch 05; the stack's least drops there)
run more-tyrian $((SECONDS_PER_GAME + 150)) slot=1 'using SDMMC' 'Game data found: .*tyrian1\.lvl' 'Welcome to\.\.\. >> OpenTyrian' \
	'Audio: 11025 Hz' 'First frame'
# (the alert waits for a key, which esp-emu can't press: the switch back to the launcher isn't reached)
run more-tyrian-nodata 30 cs=2 'using SDSPI' 'No game data: .*tyrian1\.lvl' '!Game data found'
run more-celeste "$SECONDS_PER_GAME" cs=2 'using SDSPI' 'Game data found: .*gfx\.bmp' 'Celeste: ready' 'Audio: 22050 Hz' 'Celeste: music .*mus40\.pcm playing' \
	'First frame' '!Celeste: (no|can.t|music .* missing|music unreadable)'
run more-celeste-nodata 30 slot=1 'using SDMMC' 'No game data: .*gfx\.bmp' '!Game data found'
run more-wolf3d "$SECONDS_PER_GAME" cs=2 'using SDSPI' 'Game data found: .*wolf3d/shareware/VSWAP\.WL1' 'Game layout: Wolf3d Shareware v1\.4' \
	'Audio: 22050 Hz' 'First frame'
run more-wolf3d-nodata 30 slot=1 'using SDMMC' 'No game data: .*VSWAP\.WL1' '!Game data found'
# NXEngine logs to stdout: its errors as " error << ... >>"; " >> music(N)" a song asked for, "Org-02 detected" one loaded
run more-cavestory "$SECONDS_PER_GAME" cs=2 'using SDSPI' 'Game data found: .*stage\.dat' 'Audio: 22050 Hz' 'First frame' \
	' >> music\([1-9][0-9]*\)' 'Org-0[23] detected' '! error << '
run more-cavestory-nodata 30 slot=1 'using SDMMC' 'No game data: .*stage\.dat' '!Game data found'
run more-doom "$SECONDS_PER_GAME" cs=2 'using SDSPI' 'IWAD found' 'G_DoPlayDemo'
[ $FAILED = 0 ] && echo "emulator test passed" || { echo "emulator test FAILED" >&2; exit 1; }
