# Graphics

The game's pictures in one flat folder, every file straight-alpha RGBA PNG:

- `NNNNN.png`: sprite number NNNNN (the number the map, items and characters use). The
  original sprites are 13,976 files (numbers 1 to 34191); sprite 5 is the setup screen's
  backdrop (a 128 x 128 seamless tile made from the website's `back4.gif`: blue channel,
  3x3 median + 0.6 blur against its dither, auto-levelled, x0.36, as red).
  Numbers 34768 to 65535 are kept for sprites made later (the item's sprite field and the
  client's sprite table reach 65535).
  2,265 pictures of the original's characters were repaired in December 2026: arms that came through a cape, jagged
  edges of capes, a blade that went through the body. The originals are in git history, before `2c0f2016a`.
- `art.toml`: the art that has a name, one row each: the art added with Studio's Art workspace, the characters put here
  by Sprite Studio, and the original's scenery, doors and lamps. A row is name, kind, first number, how many numbers,
  animation; a wall's also what it blocks, that of a character or of somebody in chains the figure it is drawn from
  (`Resources/Figures`, if any).
  Then what the picture is to the light, which the client reads: its form (`thing`, `wall`, `window`, `arch`,
  `door ...`, `fence ...`, `no shadow`), the row of its flame, and where it touches the ground. Set these on Studio's
  Art page; the client never guesses them from the picture.
  Pictures removed there go to `.removed/`, which is not committed.
- `stone_red.png`, `stone_navy.png`: one repeat (90 x 102) of the interface frame's
  stone; each tiles without a seam. Red for the panels and chat, navy for the side
  columns and the setup screen's box. The navy has the red's level less 2 as its blue
  level (0 to 5 of 31).
- `border_top.png`, `border_bottom.png` (100 x 2), `border_left.png`, `border_right.png`
  (2 x 100), `divider.png` (100 x 1): the frames' gold lines, repeated along their edge.
- `mark_offer.png`, `mark_answer.png`: the "!" and "?" over somebody with a quest, in grey; the client gives them
  their color.

The client's `make package` copies them, and `art.toml`, into the package's `gfx32/`; Studio reads the
folder directly. The original BMPs and the scripts that converted them are in git history
(before the commit that flattened this folder) and in `Resources/merc2gfxsrc.zip`; a
packing format for the shipped game comes later.
