#!/bin/sh
# Checks cavestory/upstream/ against NXEngine 1.0.0.6 as released (Caitlin Shaw's nx-src-1006.tar.bz2, GPLv3; no
# git history of it exists, so the tree is imported whole and never edited): the tarball fetched into
# build/cavestory-dl/ (SHA-256 checked; later runs reuse it) and compared file by file.
#   cavestory/tools/check_upstream.sh
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
for t in curl tar bzip2; do
	command -v $t >/dev/null || { echo "$t is not installed" >&2; exit 1; }
done
URL=http://nxengine.sourceforge.net/dl/nx-src-1006.tar.bz2
SHA256=cf9cbf15dfdfdc9936720a714876bb1524afbd2931e3eaa4c89984a40b21ad68
DL="$ROOT/../build/cavestory-dl"
mkdir -p "$DL"
if [ ! -f "$DL/nx-src-1006.tar.bz2" ] || [ "$(sha256sum "$DL/nx-src-1006.tar.bz2" | cut -d' ' -f1)" != $SHA256 ]; then
	curl -fsSL -o "$DL/nx-src-1006.tar.bz2.part" "$URL"
	got=$(sha256sum "$DL/nx-src-1006.tar.bz2.part" | cut -d' ' -f1)
	[ "$got" = $SHA256 ] || { rm -f "$DL/nx-src-1006.tar.bz2.part"; echo "nx-src-1006.tar.bz2: checksum mismatch: $got" >&2; exit 1; }
	mv "$DL/nx-src-1006.tar.bz2.part" "$DL/nx-src-1006.tar.bz2"
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
tar xjf "$DL/nx-src-1006.tar.bz2" -C "$TMP"
diff -r "$TMP/nx" "$ROOT/upstream" >&2 || { echo "cavestory/upstream differs from NXEngine 1.0.0.6" >&2; exit 1; }
echo "cavestory/upstream: NXEngine 1.0.0.6 as released ($(find "$ROOT/upstream" -type f | wc -l) files)"
