# Graphics

Working folder for the graphics pipeline upgrade.

- `tools/extract.sh` fills `Base/` with the original graphics from
  `Resources/merc2gfxsrc.zip`, keeping the archive's file names:
  - `Base/gx00/`: the 13,099 24-bit source BMPs of the gx00 sprites
    (`gfx_bmpall/`). The game's gx00.dat holds them reduced to RGB565, so
    these are better than anything that can be unpacked from it.
  - `Base/pnglib/`: the 854 pnglib sprites (`gfx_pngall/`).
  - `Base/pnglib_drafts/`: 456 earlier renders (January 2001) of pnglib
    sprites (`gfx_pngall/sik/`); 392 differ from the shipped February 2001
    versions. The game doesn't use them.
  - `Base/loose/`: the 23 loose files (`gfx/`), which the game doesn't ship.

  It then checks them against the packaged graphics (`Resources/Packaged
  Graphics`), read by the client's own `sprite_files.c` through
  `tools/extract_sprites.c`, using `tools/verify_sources.py`. Every source BMP
  must reduce exactly to its packed sprite, and pnglib and the loose files must
  be identical byte for byte. `extract_sprites` on its own unpacks a package
  (gx00 as 24-bit BMPs expanded from RGB565, pnglib byte for byte).
- `tools/convert_png.py` converts `Base/` into 8-bit RGBA PNGs in `Converted/`,
  keeping each file's name and folder. Magenta becomes transparent, and the
  premultiplied 3ds Max alpha becomes straight alpha, the same way `render.c`
  handles them. The docstring has the exact rules.
