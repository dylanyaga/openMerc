# Original developer notes

Notes that came with the v2 source (initial upload 2013-03-22; `Equip.txt` last
touched 2017). They used to sit in `Source/Client/`, but they are mostly about
the server and the world data. Nothing reads them: they are reference only.
Kept as they were, apart from one file name (`svr_act.c` is `act.cpp` now).

| File | What it is | Named in the code since? |
|---|---|---|
| [anis.txt](anis.txt) | Animation frames of a character sprite set: idle 0, walk 1-8, turn, pick up/drop, three attacks, bow, wave, give/use, magic, in chains (94) | no |
| [spritelist.txt](spritelist.txt) | Which sprite set is which character type (0 templar m, 1 seyan m, ... 10 grolm, 16 gargoyle, ... 30 minor god m; 14 is not listed) | no |
| [npc.txt](npc.txt) | Server AI: how `errno` reports an action's result, group 1 (never attacked), the shout codes, the attack groups (city guards, the houses, labyrinth parts G1-G13, mines, Black Stronghold, ...), the special drivers and sub-drivers | the special drivers: `NSP_*` / `NSS_*` in `Source/Server/src/core/npc_special.h`; shout codes and attack groups are still numbers (`npc.shout_code`, the group data) |
| [use_info.txt](use_info.txt) | The item use flags (`IF_USE`, `IF_USEACTIVATE`, `IF_USEDEACTIVATE`, `IF_USEDESTROY`) and how some item drivers use `data[]` (create item, door, lock pick, potion mix, stone sword, pentagram) | the drivers and their slots: `IDR_*` / `IDD_*` in `Source/Common/itemdrivers.h` |
| [Equip.txt](Equip.txt) | The design table for weapons and armour: value, the skill/agility/strength needed, price, max damage, power, per material (bronze to titanium) | no: the real values are the item templates in `Source/Server/content/item_templates/` |

## Sprite sets: how the numbers worked, and the missing 14

The numbers in these notes are those of the original. Since 2026-12-27 a sprite goes by a name instead
([Resources/Sprites](../../Resources/Sprites/README.MD)): set 0 is `characters/templar_m`.

A character's `sprite` was the first image of its sprite set:
`sprite = 2000 + set × 1024` (set 0 = 2000, templar m; set 16 = 18384,
gargoyle). Each set owned a block of 1024 image numbers; the animation frames
of [anis.txt](anis.txt) are offsets inside the block, per direction.

**Set 14 is not a lost character.** Its block, 16336–17359, held world
graphics instead (checked 2026-11-22 against `content/` and the client of that day):
- no character template used it; the templates used sets 0–29 except 14
  (set 30, "minor god m", wasn't used by any template either: it is for the
  gods' own characters, given with `#sprite`);
- 359 item templates and 6,843 placed items had sprites from 16350 to 17074:
  Mine Walls (5,277 placed), pentagrams, Black Stronghold iron doors and
  walls, stone piles, green balls, candlesticks, fire bowls, bookshelves,
  campfires, traps;
- 44,198 map tiles used sprites from 16430 to 17061;
- the original client drew a character shadow only for sprites 2000–16335 and above
  17360 (`dd_shadow` in `Source/Client/dd.c`, tag `v2-legacy`): exactly set 14's block is left
  out;
- the client's "mine hack" (`engine.c` there) swapped the mine wall sprites 16336–16421 for
  lower ones when walls were hidden: the block started with the mine walls. (Today the file of
  each mine wall names its low picture.)

So the original developers seem to have used slot 14's image range for world
objects and skipped it in the list.

**A trap that is gone:** the god command `#sprite <character> <set>` accepted sets 0–31, and
set 14 turned the NPC into mine-wall/furniture images. The command takes a name now
(`#sprite <character> templar_m`). Sets 30 and 31 are real: they aren't in `gx00`, but `pnglib`
holds a full 392-image character set for each (30 is the list's "minor god
m", 31 isn't listed: the minor god as a woman), and the original client's sprite table (34768 entries) ended
exactly after set 31.
