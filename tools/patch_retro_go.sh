#!/bin/sh
# Writes the patched retro-go tree the firmware and the PC tools are built from into <output dir>: retro-go (the
# submodule, never edited in place), plus target/byteboi-2, plus patches/*.diff applied in name order without fuzz
# (a patch that no longer fits fails instead of landing in the wrong place), plus our apps: duke3d (duke3d/, with
# chocolate_duke3D patched by duke3d/tools/patch_duke.sh), opentyrian (opentyrian/, with OpenTyrian patched by
# opentyrian/tools/patch_opentyrian.sh), celeste (celeste/, with ccleste patched by celeste/tools/patch_celeste.sh),
# wolf3d (wolf3d/, with Wolf4SDL patched by wolf3d/tools/patch_wolf3d.sh) and cavestory (cavestory/, with NXEngine
# patched by cavestory/tools/patch_cavestory.sh), the last four on the shared platform
# games/common as components/byteboi_game. Patched in a scratch tree, then copied over by content:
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
# gwenesis's 68000 tables packed, the m68ki_tables_packed.h patch 51 includes (checked against the originals)
python3 "$ROOT/tools/m68k_tables.py" "$TMP/gwenesis/components/gwenesis/src/cpus/M68K"
# Our tabs' images (<app>/launcher, from <app>/tools/make_launcher_images.py) added to the launcher's built-in ones,
# in gen_images.py's format. Not gen_images.py itself: upstream's images.c lags its themes/default PNGs
python3 - "$TMP/launcher/main/images.c" "$ROOT"/duke3d/launcher/*.png "$ROOT"/opentyrian/launcher/*.png "$ROOT"/celeste/launcher/*.png \
	"$ROOT"/wolf3d/launcher/*.png "$ROOT"/cavestory/launcher/*.png <<'EOF'
import os, sys
path, pngs = sys.argv[1], sys.argv[2:]
src = open(path, newline="").read()
head = "const binfile_t *builtin_images[] = {"
assert src.count(head) == 1, "images.c: no builtin_images"
defs = refs = ""
for p in pngs:
    data, name = open(p, "rb").read(), os.path.basename(p)
    hexdata = "".join("\\x%02X" % c for c in data)
    lines = '"\n"'.join(hexdata[i:i + 100] for i in range(0, len(hexdata), 100))
    defs += 'static const binfile_t %s = {"%s", %d, {\n"%s"\n}\n};\n\n' % (name[:-4], name, len(data), lines)
    refs += "&%s,\n" % name[:-4]
open(path, "w", newline="").write(src.replace(head, defs + head + refs))
EOF
# By content (--checksum), without the times (no -t): a changed file gets the current time. Left alone: the build's
# own files (build/, <app>/sdkconfig, rg_tool.py's partitions.csv) and our apps (below); sdkconfig anchored: the
# target's own (components/retro-go/targets/byteboi-2/sdkconfig) must be copied
rsync -rlp --checksum --delete --exclude /$MARKER --exclude build --exclude '/*/sdkconfig' --exclude '/*/sdkconfig.old' \
	--exclude /partitions.csv --exclude /duke3d --exclude /opentyrian --exclude /celeste --exclude /wolf3d \
	--exclude /cavestory --exclude /components/byteboi_game "$TMP/" "$OUT/"
touch "$OUT/$MARKER"
# Our own app, Duke Nukem 3D (duke3d/): its sources, and chocolate_duke3D with duke3d/patches in duke3d/chocolate
rsync -a --delete --exclude /patches --exclude /tools --exclude /data --exclude /launcher --exclude /chocolate --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/duke3d/" "$OUT/duke3d/"
sh "$ROOT/duke3d/tools/patch_duke.sh" "$OUT/duke3d/chocolate"
# OpenTyrian (opentyrian/): its sources, and OpenTyrian with opentyrian/patches in opentyrian/upstream; the platform
rsync -a --delete --exclude /patches --exclude /tools --exclude /data --exclude /launcher --exclude /upstream --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/opentyrian/" "$OUT/opentyrian/"
sh "$ROOT/opentyrian/tools/patch_opentyrian.sh" "$OUT/opentyrian/upstream"
# Celeste (celeste/): its sources, and ccleste with celeste/patches in celeste/upstream
rsync -a --delete --exclude /patches --exclude /tools --exclude /launcher --exclude /upstream --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/celeste/" "$OUT/celeste/"
sh "$ROOT/celeste/tools/patch_celeste.sh" "$OUT/celeste/upstream"
# Wolfenstein 3D (wolf3d/): its sources, and Wolf4SDL with wolf3d/patches in wolf3d/upstream
rsync -a --delete --exclude /patches --exclude /tools --exclude /launcher --exclude /upstream --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/wolf3d/" "$OUT/wolf3d/"
sh "$ROOT/wolf3d/tools/patch_wolf3d.sh" "$OUT/wolf3d/upstream"
# Cave Story (cavestory/): its sources, and NXEngine with cavestory/patches in cavestory/upstream
rsync -a --delete --exclude /patches --exclude /tools --exclude /launcher --exclude /upstream --exclude build \
	--exclude sdkconfig --exclude sdkconfig.old "$ROOT/cavestory/" "$OUT/cavestory/"
sh "$ROOT/cavestory/tools/patch_cavestory.sh" "$OUT/cavestory/upstream"
rsync -rlp --checksum --delete "$ROOT/games/common/" "$OUT/components/byteboi_game/"
