# Original developer notes

Notes that came with the v2 source (initial upload 2013-03-22; `Equip.txt` last
touched 2017). They used to sit in `Source/Client/`, but they are mostly about
the server and the world data. Nothing reads them: they are reference only.
Kept as they were, apart from one file name (`svr_act.c` is `svr_act.cpp` now).

| File | What it is | Named in the code since? |
|---|---|---|
| [anis.txt](anis.txt) | Animation frames of a character sprite set: idle 0, walk 1-8, turn, pick up/drop, three attacks, bow, wave, give/use, magic, in chains (94) | no |
| [spritelist.txt](spritelist.txt) | Which sprite set is which character type (0 templar m, 1 seyan m, ... 10 grolm, 16 gargoyle, ... 30 minor god m; 14 is not listed) | no |
| [npc.txt](npc.txt) | Server AI: how `errno` reports an action's result, group 1 (never attacked), the shout codes, the attack groups (city guards, the houses, labyrinth parts G1-G13, mines, Black Stronghold, ...), the special drivers and sub-drivers | the special drivers: `NSP_*` / `NSS_*` in `Source/Server/chardata.h`; shout codes and attack groups are still numbers (`NPD_SHOUTCODE`, the group data) |
| [use_info.txt](use_info.txt) | The item use flags (`IF_USE`, `IF_USEACTIVATE`, `IF_USEDEACTIVATE`, `IF_USEDESTROY`) and how some item drivers use `data[]` (create item, door, lock pick, potion mix, stone sword, pentagram) | the drivers and their slots: `IDR_*` / `IDD_*` in `Source/Server/itemdrivers.h` |
| [Equip.txt](Equip.txt) | The design table for weapons and armour: value, the skill/agility/strength needed, price, max damage, power, per material (bronze to titanium) | no: the real values are the item templates in `Source/Server/content/item_templates/` |
