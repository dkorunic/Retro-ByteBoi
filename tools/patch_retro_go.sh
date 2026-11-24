#!/bin/sh
# Writes the patched retro-go tree the firmware and the PC tools are built from into <output dir>: retro-go (the
# submodule, never edited in place), plus target/byteboi-2, plus patches/*.diff applied in name order without fuzz
# (a patch that no longer fits fails instead of landing in the wrong place). rsync keeps unchanged files' times, so
# rebuilding a kept tree (tools/build.sh's build/retro-go) only recompiles what changed.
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
rsync -a --delete --exclude .git --exclude /$MARKER --exclude build --exclude sdkconfig --exclude sdkconfig.old \
	--exclude /partitions.csv --exclude /components/retro-go/targets/byteboi-2 "$ROOT/retro-go/" "$OUT/"
touch "$OUT/$MARKER"
rsync -a --delete "$ROOT/target/byteboi-2/" "$OUT/components/retro-go/targets/byteboi-2/"
for p in "$ROOT"/patches/*.diff; do
	patch -s -p1 -F0 --no-backup-if-mismatch -d "$OUT" -i "$p" || { echo "patch $(basename "$p") does not apply" >&2; exit 1; }
done
