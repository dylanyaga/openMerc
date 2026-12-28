# The world as text

The world's built content, what a new world is made from (`merc-server
init`: these files loaded into a new world.db, then populated): every
kind of character and item in use (`char_templates/`, `item_templates/`), every NPC and every placed item (in use, not carried,
on the map: doors, chests, torches, signs), and the map's built layers per
32x32 chunk (`map/CC-RR.toml`: sprite, fsprite, flag bits 0-31, and `zone`, the
weather zone of each tile, only in chunks that have one; `decor`, a row `[x, y,
sprite, right, down]` for each decoration, and `item_shift`, a row `[x, y,
right, down]` for each tile that draws its item elsewhere than on the floor),
and the weather zones
themselves (`zones/NNNNN-<name>.toml`: a name, a list of effects that are always there, each a kind and a
strength in percent, and what weather each season may bring; zone 1 is the Strange Forest), the named areas
(`areas.toml`) and the crafting recipes (`recipes/`, one file for each book of them). First
written by `merc-server dump-content` from the old `.dat` world. Format and
rules: `src/storage/content.h`, `Common/toml.h`.

- A sprite goes by its name, its place in `Resources/Sprites` without the
  ending: `sprite = ["things/doors/marble_west_east.shut",
  "things/doors/marble_west_east.open"]`, `""` for none. `load-content` refuses
  a name that is not there and says where it stands. Only the map's chunks have
  numbers, and these are their own: `map/legend.toml` says which sprite each one
  is (`551 = "ground/grass.1"`). Studio and `dump-content` write its lines; a
  sprite renamed in Studio is renamed in all these files. Rules:
  `Common/sprite_ids.h`.
- An NPC on the map is a file in `npcs/`: its kind (`temp`, a number of
  `char_templates/`), its place (`x`, `y`, `npc_rest_dir`, the doors and lights
  it looks after, its patrol; `npc_rest_pos` only when it goes back to another
  tile than it stands on) and the values that are its own: name and texts,
  belongings (`item`, `worn`, `gold`, `npc_sale`), friends and enemies (`group`,
  `npc_help_group`, `npc_attack_groups`) and whether it wanders. Everything else
  is the kind's. `char_templates/` has the kinds, the players' classes and the
  characters the game calls up; the two folders share the numbers. Rules:
  `Common/placed_npc.h`.
- A file in `item_templates/` is a kind of thing. A placed item's file holds its kind
  (`temp`), its place (`x`, `y`) and the values that are its own, nothing else:
  `name`, `reference`, `description`, `sprite`, `active`, and `own_data`, a row
  `[slot, value]` for each data slot. Everything else is the kind's, so a change
  of the kind changes all that are placed. Rules: `Common/placed_item.h`.
- A quest is a file in `quests/` (`NNNN-<title>.toml`): the NPC who gives it
  (`giver`) and, if another, the one it ends with (`ender`), both numbers of
  `npcs/`; the texts (`offer`, `underway`, `done`), the suggested `rank`, the
  quests it comes `after`; a row for each objective, `["kill", "Rats killed", 8,
  "kind", 100]`, and for each reward, `["exp", 68]`. What it asks to `collect`
  is a quest item, a kind with driver 71: `["collect", "Rat tails", 4,
  "item", 1316, "kind", 100, "chance", 50]`, or `"chest"` and a placed item's
  number. It is only there for players on the quest. `"instead_of", 105` after
  the item: whoever is on the quest does not find this ordinary item in the
  graves of his kills. Rules: `Common/quest_text.h`.
  - Objectives: `kill` (`"kind"`, `"npc"`, `"class"`, `"group"`, `"area"`),
    `bring` (ordinary items, `"item"`), `collect`, `deliver` (a quest item the
    player gets when he takes the quest; needs an `ender`), `talk` (`"npc"`),
    `explore` (`"area"`, a name in `areas.toml`), `use` (`"thing"` and a placed
    item's number, as often as there are things; `"with"` an item in the hand)
    and `points` (spends those earned with the Cityguard).
  - Rewards: `exp`, `gold` (in silver), `item`, `skill`, `points` and `lesson`
    (experience for so many points). Of those under `choice`, not `rewards`,
    the player picks one.
  - `repeat`: `"never"`, `"always"`, `"hours"` (with `repeat_hours`),
    `"until_known"` (while the player lacks its skill; once for those who know it already) or `"trade"` (settled on
    the spot, as often as the player can pay).
- What the NPCs answer when somebody talks to them is in `knowledge/`: a file
  for each `npc_know_area` (`NNNN-<name>.toml`, 0000 is what every NPC knows),
  a row for each answer, `[["!where", "?old", "!mill", "?"], "By the river."]`:
  words with a `!` must be said, words with a `?` may be. Beside them
  `words.toml` (words that are not read, and words read as another one),
  `riddles.toml` and `switches.toml` (the labyrinth's riddlers and the notes on
  its switches).
- `tables/` holds small tables the game picks from: `treasures.toml` (what evil
  creatures, stone piles and crystals give), `gear.toml` (what a crystal's
  creatures wear), `rare-weapons.toml`, `special-armor.toml` (what a treasure
  chest gives as a special piece, and its look), `labyrinth.toml` (its parts and
  who guards them) and `soulstone.toml` (what a soulstone changes and raises). Each table says above it what its rows hold.
- Files are TOML; in the other records only fields that aren't zero are written. A file's number
  counts; the name after it is for people.
- To change the world: edit the files, then `merc-server load-content` (in
  Studio: *File > Push to server*), also while the server runs. NPCs that
  are new or changed come ten seconds later. `merc-server reload-content`
  (server stopped) makes all NPCs again and clears what lies loose on the
  ground; players keep what they have. Or the other way round: change the
  world and run `merc-server dump-content` to update these files.
- `make test` checks that a world made from these files dumps back to
  exactly these files (tests/test_content.cpp). After changing them, build the
  test world again: `rm -rf .obj/seed .obj/testworld && make testworld`.
