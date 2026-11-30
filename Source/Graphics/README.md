# Graphics

Working folder for the graphics pipeline upgrade.

- `tools/extract.sh`: unpacks the client's packaged graphics
  (`Resources/Packaged Graphics`) into `Base/`. It builds
  `tools/extract_sprites.c`, which links the client's own readers
  (`Source/Client/src/gfx/sprite_files.c`) unchanged.
  - `Base/gx00/NNNNN.bmp`: the 13,099 gx00 sprites as 24-bit BMPs (the form
    the packer read). gx00 stores RGB565, expanded here by bit replication; the
    original 1999 BMPs (`Resources/merc2gfxsrc.zip`) differ by at most 7 per
    channel.
  - `Base/pnglib/NNNNN.png`: the 854 pnglib entries, byte for byte.
  - `Base/loose/`: the 23 loose files from `GFX/`, copied unchanged (the game
    doesn't ship them).
  - No sprite number appears in more than one of the three.
- `tools/convert_png.py`: converts `Base/` into 8-bit RGBA PNGs in `Converted/`,
  keeping each file's name and folder. Magenta becomes transparent, and the
  premultiplied 3ds Max alpha is turned into straight alpha, the same way
  `render.c` handles it. The docstring has the exact rules.
