#!/bin/sh
# Builds the Retro-ByteBoi firmware images (whole flash images, written at 0x0): build/retro-byteboi.bin from
# partitions.csv and the more-games image build/retro-byteboi-more.bin from partitions-more.csv. The patched retro-go
# tree (tools/patch_retro_go.sh) in build/retro-go, the apps both tables list (each built once: an app runs from any
# partition) and a bootloader for the byteboi-2 target, merged with each table, each app at its offset. Run it from an
# ESP-IDF shell.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B="$ROOT/build"
command -v idf.py >/dev/null || { echo "run from an ESP-IDF shell: . ~/esp/esp-idf/export.sh" >&2; exit 1; }
VERSION=$(git -C "$ROOT" describe --tags --always --dirty 2>/dev/null || echo unknown)
sh "$ROOT/tools/patch_retro_go.sh" "$B/retro-go"

cd "$B/retro-go"
IMAGES="partitions.csv:retro-byteboi.bin partitions-more.csv:retro-byteboi-more.bin"
# Both tables' apps, each once, in the order first listed
APPS=$(awk -F' *, *' '$2 == "app" && !seen[$1]++ { printf "%s ", $1 }' "$ROOT/partitions.csv" "$ROOT/partitions-more.csv")
# ESP-IDF only reads the target's sdkconfig (SDKCONFIG_DEFAULTS) when it creates an app's sdkconfig: start over
# when the target's changed (or an app's own additions: target/byteboi-2/<app>.sdkconfig, duke3d/sdkconfig.defaults),
# or its edits would be silently ignored
for app in $APPS; do
	for defaults in components/retro-go/targets/byteboi-2/sdkconfig components/retro-go/targets/byteboi-2/$app.sdkconfig \
		$app/sdkconfig.defaults; do
		[ ! -f $app/sdkconfig ] || [ ! -f $defaults ] || [ ! $defaults -nt $app/sdkconfig ] || rm $app/sdkconfig
	done
done
PROJECT_VER="$VERSION" python3 rg_tool.py --target byteboi-2 --no-networking build $APPS
(cd prboom-go && idf.py bootloader >/dev/null) # rg_tool builds the apps only
for pair in $IMAGES; do
	table=${pair%%:*} image=${pair#*:}
	# --flash-size: neither this nor merge_bin otherwise checks that the table ends within the 4 MB flash
	python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" -q --flash-size 4MB "$ROOT/$table" \
		"$B/${image%.bin}.partitions.bin" || { echo "$table doesn't fit the 4 MB flash" >&2; exit 1; }
	# "offset file" per app; esptool doesn't check that an app fits its partition, so check here
	PARTS=$(awk -F' *, *' '$2 == "app" { print $1, $4, $5 }' "$ROOT/$table" | while read -r app offset size; do
		bin=$app/build/$app.bin
		[ "$(wc -c < "$bin")" -le $((size)) ] || { echo "$bin: $(wc -c < "$bin") bytes, partition $((size)) in $table" >&2; exit 1; }
		echo "$offset $bin"
	done)
	python3 -m esptool --chip esp32 merge_bin -o "$B/$image" --flash_mode dio --flash_freq 80m --flash_size 4MB \
		0x1000 prboom-go/build/bootloader/bootloader.bin 0x8000 "$B/${image%.bin}.partitions.bin" $PARTS
done
echo "build/retro-byteboi.bin, build/retro-byteboi-more.bin ($VERSION): write either at 0x0"
