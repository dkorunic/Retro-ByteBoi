#!/bin/sh
# Writes the patched retro-go tree the firmware and the PC tools are built from into <output dir>: retro-go (the
# submodule, never edited in place), plus target/byteboi-2, plus patches/*.diff applied in name order without fuzz
# (a patch that no longer fits fails instead of landing in the wrong place), plus our duke3d app (duke3d/, with
# chocolate_duke3D patched by duke3d/tools/patch_duke.sh). Patched in a scratch tree, then copied over by content:
# unchanged files keep their times, so rebuilding a kept tree (tools/build.sh's build/retro-go) only recompiles what
# changed (patching in place rewrote every patched file at every run, patch 01's config.h too: nearly everything).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$1
[ -n "$OUT" ] || { echo "usage: $0 <output dir>" >&2; exit 1; }
command -v patch >/dev/null || { echo "patch is not installed" >&2; exit 1; }
command -v rsync >/dev/null || { echo "rsync is not installed" >&2; exit 1; }
[ -f "$ROOT/retro-go/rg_tool.py" ] || { echo "the retro-go submodule is empty: git submodule update --init" >&2; exit 1; }

# Only ever replace a directory this script made (or an empty one), never e.g. "." by mistake.
MARKER=.patched-by-retro-byteboi
if [ -d "$OUT" ] && [ ! -e "$OUT/$MARKER" ] && [ -n "$(ls -A "$OUT")" ]; then
	echo "$OUT exists and wasn't made by $0, refusing to replace it" >&2
	exit 1
fi
mkdir -p "$OUT"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
rsync -a --exclude .git "$ROOT/retro-go/" "$TMP/"
rsync -a --delete "$ROOT/target/byteboi-2/" "$TMP/components/retro-go/targets/byteboi-2/"
for p in "$ROOT"/patches/*.diff; do
	patch -s -p1 -F0 --no-backup-if-mismatch -d "$TMP" -i "$p" || { echo "patch $(basename "$p") does not apply" >&2; exit 1; }
done
# By content (--checksum), without the times (no -t): a changed file gets the current time. Left alone: the build's
# own files (build/, <app>/sdkconfig, rg_tool.py's partitions.csv) and duke3d/ (below); sdkconfig anchored: the
# target's own (components/retro-go/targets/byteboi-2/sdkconfig) must be copied
rsync -rlp --checksum --delete --exclude /$MARKER --exclude build --exclude '/*/sdkconfig' --exclude '/*/sdkconfig.old' \
	--exclude /partitions.csv --exclude /duke3d "$TMP/" "$OUT/"
touch "$OUT/$MARKER"
# Our own app, Duke Nukem 3D (duke3d/): its sources, and chocolate_duke3D with duke3d/patches in duke3d/chocolate
rsync -a --delete --exclude /patches --exclude /tools --exclude /data --exclude /chocolate --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/duke3d/" "$OUT/duke3d/"
sh "$ROOT/duke3d/tools/patch_duke.sh" "$OUT/duke3d/chocolate"
