#!/bin/sh
# Writes tyrian-data.zip (the release attaches it): Tyrian 2.1's data (freeware, tools/get_data.sh's) as roms/tyrian/
# on the SD card, ready to unzip at the card's root. Without the DOS tools (setup, network, order, helpers and their
# documents): only the game's files, its licence, and tyrian.exe, the launcher's one entry in the Tyrian tab.
#   opentyrian/tools/make_data.sh <output dir>
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
[ -f "$ROOT/data/tyrian1.lvl" ] || { echo "no opentyrian/data: opentyrian/tools/get_data.sh" >&2; exit 1; }
command -v zip >/dev/null || { echo "zip is not installed" >&2; exit 1; }
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/roms/tyrian" "$OUT"
for f in "$ROOT"/data/*; do
	case $(basename "$f") in
	tyrian.exe) ;;
	*.exe | *.ovl | setup.* | netterm.int | order.tfp | modems.txt | helpme.doc | manual.doc | order.doc | shipedit.doc) continue ;;
	esac
	cp "$f" "$TMP/roms/tyrian/"
done
OUT=$(cd "$OUT" && pwd)
rm -f "$OUT/tyrian-data.zip"
(cd "$TMP" && zip -qrX9 "$OUT/tyrian-data.zip" roms)
echo "$OUT/tyrian-data.zip: $(ls "$TMP/roms/tyrian" | wc -l) files, $(du -k "$OUT/tyrian-data.zip" | cut -f1) KB"
