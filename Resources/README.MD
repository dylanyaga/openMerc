# Resources

The game's assets and the original archives.

| What | Where |
|---|---|
| [`Sprites`](Sprites/README.MD) | the pictures, in folders by what they show; beside a picture, where needed, a text file that says what it is |
| `Figures` | the characters made with `Source/SpriteStudio`, one text file each; in `poses` the movements they share, in `wardrobe` the clothes, hair, beards, weapons and emblems they can put on and the parts only lizards or spiders have, in `presets` whole looks |
| `Packaged Graphics` | the sprites packed as the client up to 2026 read them (nothing uses them now but a test of Studio's import): `gx00.dat` and `pnglib.dat` with their `.idx` indexes, and the `GFX` folder |
| `Sound/sfx` | the sound effects, numbered WAV files the client plays |
| the original archives | `merc2.tgz` (the original server source), `merc2.zip` (the original client source), `merc2gfxdat.zip` (the original graphics data), `merc2gfxsrc.zip` (the original graphics assets), `merc2sfx.zip` (the original sound effects) |

The Borland compiler and the DirectDraw DLL workaround that used to be here were only needed by the
original Borland/DirectDraw client; that build lives in the `v2-legacy` tag (and in git history). The
current client builds with gcc/MinGW and SDL3 ([Source/Client](../Source/Client/README.MD)).
