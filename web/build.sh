#!/bin/sh
# Assembles the browser installer site (GitHub Pages) into <out dir>: the page, a manifest per firmware for
# <version>, demo.gif, duke3d.gif, both firmware images (whole flash images, written at 0x0: the main one and the
# more-games one), and ESP Web Tools (built on Espressif's
# esptool-js) served from the site itself, its npm package checked against a pinned hash.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1 FIRMWARE=$2 MORE_FIRMWARE=$3 VERSION=$4
if [ -z "$OUT" ] || [ ! -f "$FIRMWARE" ] || [ ! -f "$MORE_FIRMWARE" ] || [ -z "$VERSION" ]; then
	echo "usage: $0 <out dir> <retro-byteboi.bin> <retro-byteboi-more.bin> <version>" >&2
	exit 1
fi
EWT_VERSION=10.4.0
EWT_INTEGRITY=sha512-3pwkeFFm5Fj7UQo8SJNYK5RXrtNCpq6X9QoI6bMT4GBZWgrJqjn0YvM9ihG74BtMoSFYXfmDtkehuxe50PTMPQ==

[ ! -e "$OUT" ] || [ -z "$(ls -A "$OUT")" ] || { echo "$OUT must be empty or missing" >&2; exit 1; }
# The whole image starts with the 2nd-stage bootloader at 0x1000 (0xE9 is the ESP image magic): not, say, the app
# alone (an app's .bin), which written at 0x0 would leave the ByteBoi unbootable.
for f in "$FIRMWARE" "$MORE_FIRMWARE"; do
	[ "$(od -An -tx1 -j4096 -N1 "$f" | tr -d ' ')" = e9 ] || { echo "$f isn't a whole flash image" >&2; exit 1; }
done
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
curl -sSfL -o "$TMP/ewt.tgz" "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-$EWT_VERSION.tgz"
[ "sha512-$(openssl dgst -sha512 -binary "$TMP/ewt.tgz" | base64 | tr -d '\n')" = "$EWT_INTEGRITY" ] \
	|| { echo "esp-web-tools $EWT_VERSION doesn't match its pinned hash" >&2; exit 1; }
tar -xzf "$TMP/ewt.tgz" -C "$TMP"

mkdir -p "$OUT/esp-web-tools"
cp "$TMP"/package/dist/web/*.js "$TMP"/package/LICENSE "$OUT/esp-web-tools/"
cp "$ROOT/web/index.html" "$ROOT/demo.gif" "$OUT/"
cp "$ROOT/duke3d/demo.gif" "$OUT/duke3d.gif"
cp "$FIRMWARE" "$OUT/retro-byteboi.bin"
cp "$MORE_FIRMWARE" "$OUT/retro-byteboi-more.bin"
for manifest in manifest.json manifest-more.json; do
	python3 -c 'import json, sys; m = json.load(open(sys.argv[1])); m["version"] = sys.argv[2]; json.dump(m, open(sys.argv[3], "w"), indent=2)' \
		"$ROOT/web/$manifest" "$VERSION" "$OUT/$manifest"
done
echo "site in $OUT"
