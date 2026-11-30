#!/bin/sh
# Unpacks the packaged client graphics into Base/ (see ../README.md):
#   Base/gx00/NNNNN.bmp, Base/pnglib/NNNNN.png (by extract_sprites.c, which
#   links the client's own sprite_files.c readers), Base/loose/ (the loose
#   files beside the package, copied as they are).
# usage: tools/extract.sh [graphics dir] [out dir]   (run from Source/Graphics)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=${1:-"$here/../../../Resources/Packaged Graphics"}
out=${2:-"$here/../Base"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
gcc -O2 -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing -Wall \
    -Wno-unknown-pragmas -Wno-pointer-sign -I"$here/../../Client/src" \
    -o "$tmp/extract_sprites" "$here/extract_sprites.c" "$here/../../Client/src/gfx/sprite_files.c"
"$tmp/extract_sprites" "$src" "$out"
if [ -d "$src/GFX" ]; then
    mkdir -p "$out/loose"
    cp -p "$src/GFX/"* "$out/loose/"
    echo "loose: $(ls "$out/loose" | wc -l) files"
fi
