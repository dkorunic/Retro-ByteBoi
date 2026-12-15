#!/bin/sh
# Writes the patched chocolate_duke3D tree the firmware and the PC build compile into <output dir>: the submodule
# (never edited in place) plus patches/*.diff applied in name order without fuzz (a patch that no longer fits fails
# instead of landing in the wrong place). Unchanged files keep their times, changed ones get the current time (a
# file whose patch went away too, its old content is newer than its objects): rebuilds compile what changed.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
command -v patch >/dev/null || { echo "patch is not installed" >&2; exit 1; }
command -v rsync >/dev/null || { echo "rsync is not installed" >&2; exit 1; }
[ -f "$ROOT/../chocolate_duke3D/Game/src/game.c" ] || { echo "the submodules are empty: git submodule update --init --recursive" >&2; exit 1; }

# Only ever replace a directory this script made (or an empty one), never e.g. "." by mistake.
MARKER=.patched-by-retro-byteboi
if [ -d "$OUT" ] && [ ! -e "$OUT/$MARKER" ] && [ -n "$(ls -A "$OUT")" ]; then
	echo "$OUT exists and wasn't made by $0, refusing to replace it" >&2
	exit 1
fi
mkdir -p "$OUT"
# Patched in a scratch tree, then copied over by content (--checksum) without the times (no -t)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
rsync -a --exclude .git "$ROOT/../chocolate_duke3D/" "$TMP/"
for p in "$ROOT"/patches/*.diff; do
	[ -e "$p" ] || continue
	patch -s -p1 -F0 --no-backup-if-mismatch -d "$TMP" -i "$p" || { echo "patch $(basename "$p") does not apply" >&2; exit 1; }
done
rsync -rlp --checksum --delete --exclude /$MARKER "$TMP/" "$OUT/"
touch "$OUT/$MARKER"
