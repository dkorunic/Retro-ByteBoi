#!/bin/sh
# Downloads Duke Nukem 3D 1.3D shareware (3D Realms' 1996 release, freely distributable as its LICENSE.TXT says;
# not to be committed) from the Internet Archive into data/: DUKE3D.GRP and DUKE.RTS, which the PC smoke test
# uses and which go to the SD card's roms/duke3d. SHA-256 checked. The full game's GRP works the same.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT="$ROOT/data"
URL="https://archive.org/download/3dduke13SW/Files/v1.3d%20(1998%20Repack)/3dduke13SW.zip"
ZIP_SHA256=c67efd179022bc6d9bde54f404c707cbcbdc15423c20be72e277bc2bdddf3d0e
GRP_SHA256=f943d0c2e2a0803a644a2107c81ea897dec87596d9dd1a6a432131ad6f5818d6
RTS_SHA256=3fbc1d9b221f2a6952825a511ed63756f8eac4f98001eb094a81f17cb0fd05e5

check() { echo "$2  $1" | sha256sum -c --quiet - || { echo "$1: wrong SHA-256" >&2; exit 1; }; }

if [ -f "$OUT/DUKE3D.GRP" ] && [ -f "$OUT/DUKE.RTS" ]; then
	check "$OUT/DUKE3D.GRP" $GRP_SHA256
	check "$OUT/DUKE.RTS" $RTS_SHA256
	echo "data/ already has the shareware files"
	exit 0
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
curl -fsSL -o "$TMP/3dduke13SW.zip" "$URL"
check "$TMP/3dduke13SW.zip" $ZIP_SHA256
# The zip holds an installer archive, DN3DSW13.SHR, itself a zip
unzip -q -d "$TMP" "$TMP/3dduke13SW.zip" DN3DSW13.SHR LICENSE.TXT
unzip -q -d "$TMP" "$TMP/DN3DSW13.SHR" DUKE3D.GRP DUKE.RTS
check "$TMP/DUKE3D.GRP" $GRP_SHA256
check "$TMP/DUKE.RTS" $RTS_SHA256
mkdir -p "$OUT"
mv "$TMP/DUKE3D.GRP" "$TMP/DUKE.RTS" "$TMP/LICENSE.TXT" "$OUT/"
echo "data/: DUKE3D.GRP, DUKE.RTS (and the shareware's LICENSE.TXT)"
