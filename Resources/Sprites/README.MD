# Sprites

The game's pictures. A sprite is called by its place in this folder without the ending: `things/doors/earth_west_east`.
Every file is an RGBA PNG with straight alpha.

| Folder | What is in it |
|---|---|
| `ground` | the floor: grass, streets, water |
| `scenery` | what stands on the map as part of it: walls, trees, fences, tables, pillars, rocks. What lies in `scenery/trees` is hidden with the trees, everything else with the walls |
| `things` | what stands on the map and does something: doors, lamps, chests, mine walls |
| `items` | what can be carried |
| `icons` | spells |
| `effects` | blood, mist, sparks, and creatures that rise from the ground |
| `interface` | the window's frame, fonts, ranks, marks |
| `characters` | everybody who walks, one folder each |

## A sprite's files

| File | What it is |
|---|---|
| `NAME.png` | the only picture |
| `NAME.1.png`, `NAME.2.png` ... | several: an animation, stages of wear, kinds of the same floor. They start at 1 and leave none out |
| `NAME.open.png` | a part, here the open door. A part can have several pictures too: `NAME.lit.1.png` |
| `NAME.low.png` | drawn instead while walls are hidden, or trees if it is one: a stump. Without it the sprite stays as it is |
| `NAME.toml` | what the sprite is, if that is not what every sprite is |

Names have small letters, digits and `_`.

The text file has a line for each thing worth saying. A line for one part begins with the part: `open.light = "thing"`.

| Line | What it says |
|---|---|
| `title = "Templar (M)"` | what Studio calls a character |
| `blocks = "way and sight"` | what a wall blocks where it is painted: `nothing`, `way`, `sight`, `way and sight` |
| `light = "wall"` | what it is to the light: `thing`, `wall`, `window`, `arch`, `no shadow`, `door north-south`, `door west-east`, or a `fence` (`fence north-south`, `fence north-west` ...) |
| `flame = 23` | it shines, and the light comes from this row of the picture. `-1`: it does not |
| `stands_at = [-10, 1]` | where it touches the ground, in pixels to the right of and below the middle of its tile |
| `low = "scenery/walls/lava.low"` | what is drawn instead while walls (or trees) are hidden, if it is not its own `low`: several trees can share a stump. A part that has none names itself: `open.low = "things/gate.open"` |
| `low_as_item = "yes"` | an item that looks like this is lowered too, although players can look at it: the rock of mines, which stands up again when they face it. Every other item they can look at stays as it is while walls are hidden, to be seen and used |
| `sways = "tree"` | it moves in the wind: `tree`, `bush`, `plant`, `no` |
| `twinkles = "yes"` | a floor that runs through its pictures for a moment now and then, each tile in its own time |
| `paint = "random"` | painting its first picture in Studio puts down any of them: `random`, `pattern` (a square of 4, 9, 16 ... pictures that goes with the tiles), or `one`, only itself |
| `mirror = "west"` | it is a mirror on a wall that looks `west` or `south`, the two sides of a wall that are seen. It needs a `glass` |
| `glass = [[8, 31, 51], [9, 31, 51]]` | where the glass is in the picture: for each column its number, the first row and the last row |
| `image_at = [-10, 10]` | who stands straight before the mirror is seen so many pixels to the right of and below where he stands, so that he is in the middle of the glass |
| `plays = 2` | its pictures are an animation of this kind |
| `shows = "shut"` | the part that stands for the sprite; of two states the one at rest: a door is shut, a lamp out |
| `variant_of = "scenery/walls/stone_1"` | it is like that sprite in every picture and line that it does not have itself, but for `figure` |
| `figure = "dwarf"` | Sprite Studio draws it from `Resources/Figures/dwarf.toml` |

The programs do not guess any of this from a picture.

## Characters

A character is a folder with `stand/up.png`, `walk/up.1.png`, `turn/up_to_leftup.1.png`, `attack/up.1.png` and so on, and a
text file with the folder's name. One that moves while it stands has `stand/up.1.png` to `.8.png`. The directions are
those of the map: `up` is down and to the left on the screen. Where a picture is missing, nothing is drawn.

2,265 pictures of the original's characters were repaired in December 2026: arms that came through a cape, jagged edges of
capes, a blade that went through the body. The originals are in git history, before `2c0f2016a`.

## Changing them

There is no list to keep: a picture that lies in its folder is a sprite of the game, and its name is all that the game's
files say of it. There can be 65,535, and a character counts as one.

Studio's Art workspace adds, renames and removes sprites and sets what they are to the light, and Sprite Studio puts its
characters here. What they remove goes to `.removed/`, which is not committed. To repaint a picture, save over its file.

The client reads this folder when it runs in the source tree: start it again to see what you changed. For players, `make
package` and `make dist` put a copy into the client's own folder, `sprites/`.

## Where some of them come from

- `interface/setup_backdrop.png`: the setup screen's backdrop, a 128 x 128 seamless tile made from the website's
  `back4.gif` (blue channel, 3x3 median + 0.6 blur against its dither, auto-levelled, x0.36, as red).
- `interface/stone_red.png`, `stone_navy.png`: one repeat (90 x 102) of the interface frame's stone; each tiles without a
  seam. Red for the panels and chat, navy for the side columns and the setup screen's box. The navy has the red's level
  less 2 as its blue level (0 to 5 of 31).
- `interface/border_*.png` and `divider.png`: the frames' gold lines, repeated along their edge.
- `interface/mark_offer.png`, `mark_answer.png`: the "!" and "?" over somebody with a quest, in grey; the client gives them
  their colour.
- The original BMPs and the scripts that converted them are in git history and in `Resources/merc2gfxsrc.zip`.
