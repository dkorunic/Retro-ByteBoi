#!/bin/sh
# Builds the ByteBoi-Doom firmware into build/byteboi-doom.bin (the whole flash image, written at 0x0): the patched
# retro-go tree (tools/patch_retro_go.sh) in build/retro-go, its prboom-go app and a bootloader for the byteboi-2
# target, merged with partitions.csv. Run it from an ESP-IDF shell.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/build"
command -v idf.py >/dev/null || { echo "run from an ESP-IDF shell: . ~/esp/esp-idf/export.sh" >&2; exit 1; }
VERSION=$(git -C "$ROOT" describe --tags --always --dirty 2>/dev/null || echo unknown)
sh "$ROOT/tools/patch_retro_go.sh" "$B/retro-go"

cd "$B/retro-go"
# ESP-IDF only reads the target's sdkconfig (SDKCONFIG_DEFAULTS) when it creates the app's sdkconfig: start over
# when the target's changed, or its edits would be silently ignored
[ ! -f prboom-go/sdkconfig ] || [ ! components/retro-go/targets/byteboi-2/sdkconfig -nt prboom-go/sdkconfig ] || rm prboom-go/sdkconfig
PROJECT_VER="$VERSION" python3 rg_tool.py --target byteboi-2 --no-networking build prboom-go
(cd prboom-go && idf.py bootloader >/dev/null) # rg_tool builds the app only
python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" -q "$ROOT/partitions.csv" "$B/partitions.bin"
python3 -m esptool --chip esp32 merge_bin -o "$B/byteboi-doom.bin" --flash_mode dio --flash_freq 80m --flash_size 4MB \
	0x1000 prboom-go/build/bootloader/bootloader.bin 0x8000 "$B/partitions.bin" 0x10000 prboom-go/build/prboom-go.bin
echo "build/byteboi-doom.bin ($VERSION): write at 0x0"
