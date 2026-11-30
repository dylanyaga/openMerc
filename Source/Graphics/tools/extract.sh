#!/bin/sh
# Fills Base/ with the original graphics from Resources/merc2gfxsrc.zip
# (see ../README.md):
#   Base/gx00/           gfx_bmpall/: the 24-bit source BMPs of the gx00 sprites
#   Base/pnglib/         gfx_pngall/: the pnglib sprites
#   Base/pnglib_drafts/  gfx_pngall/sik/: older renders of pnglib sprites (unused)
#   Base/loose/          gfx/: the loose files beside the package
# File names are kept as they are in the archive. Then it checks the result
# against the packaged graphics, read by the client's own sprite_files.c
# (extract_sprites.c): every source BMP must reduce to its packed RGB565
# sprite, and pnglib and the loose files must be identical.
# usage: tools/extract.sh [source zip] [package dir] [out dir]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
zip=${1:-"$here/../../../Resources/merc2gfxsrc.zip"}
pkg=${2:-"$here/../../../Resources/Packaged Graphics"}
out=${3:-"$here/../Base"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

unzip -q "$zip" -d "$tmp/src"
rm -rf "$out"
mkdir -p "$out/gx00" "$out/pnglib" "$out/pnglib_drafts" "$out/loose"
cp -p "$tmp/src/gfx_bmpall/"* "$out/gx00/"
find "$tmp/src/gfx_pngall" -maxdepth 1 -type f -exec cp -p {} "$out/pnglib/" \;
cp -p "$tmp/src/gfx_pngall/sik/"* "$out/pnglib_drafts/"
cp -p "$tmp/src/gfx/"* "$out/loose/"
for d in gx00 pnglib pnglib_drafts loose; do
    echo "$d: $(ls "$out/$d" | wc -l) files"
done

gcc -O2 -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing -Wall \
    -Wno-unknown-pragmas -Wno-pointer-sign -I"$here/../../Client/src" \
    -o "$tmp/extract_sprites" "$here/extract_sprites.c" "$here/../../Client/src/gfx/sprite_files.c"
"$tmp/extract_sprites" "$pkg" "$tmp/package" >/dev/null
mkdir -p "$tmp/package/loose"
cp -p "$pkg/GFX/"* "$tmp/package/loose/"
python3 -I "$here/verify_sources.py" "$out" "$tmp/package"
