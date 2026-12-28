# Source/Common

The headers and files the server, the client, Studio and Sprite Studio share, included as `"Common/x.h"` (`-I..` in
their Makefiles). A change here is a change to all of them: prove it with the server's `make check`
and the client's, Studio's and Sprite Studio's `make test` (Sprite Studio uses the TOML reader,
`char_motion.h`, the list of art, the sprite numbers, the file dialog, `find_folder.h`,
`ask_folder.h`, `ui_window.h` and `ui_frame.h`).

| What | Files |
|---|---|
| The wire protocol | `proto/merc.proto` (the message schema; its generated nanopb code is in `proto/gen/`, made by `proto/generate.sh`), `envelope.h/.cpp` (the framing: a marker byte, a length, one encoded message), `proto_text.h` (a text into a message's field, cut to fit), `protocol_codes.h` (the marker bytes), `challenge.h` (the answer to the login's challenge), `packet.h` (little-endian fields at any alignment) |
| Sizes and tables | `sizes.h` (the fixed array sizes of a character, its attributes), `world_limits.h` (the map's size, how many records there can be), `itemdrivers.h` (the item drivers and their data slots), `spawn_numbers.h` (the character templates items call up), `npc_numbers.h` (the placed NPCs the server cannot do without), `character_codes.h` (worn places, directions, actions), `ranks.h`, `raise_cost.h` and `speed_table.h` (rules the server applies and the client shows), `skill_table.h` (one row per skill), `flags.h` (the named bits of maps, items and characters, and the kindreds), `tile_flags.h` (the bits of a tile the client draws), `ground.h` (ground sprites that stand for a family), `spell_visuals.h` and `zone_effects.h` (what the client draws for a spell and for weather), `item_motion.h` (how an item's picture moves), `daylight.h` (sun and moon by the game's clock), `monster_classes.h` (their names, by number), `creature_experience.h` (what a creature is worth) |
| The content files | `toml.h/.cpp` (the small TOML subset), `quote.h/.cpp` (bytes as quoted text), `content_text.h/.cpp` and `content_read.h/.cpp` (writing and reading a content file, and the rules `load-content` applies), `placed.*`, `placed_item.*`, `placed_npc.*` (a placed item or NPC follows its kind: which values may be its own), `record_fields.h` and `char_layout.h` (the fields of a character and an item, by who owns them), `area_data.h`, `areas.h`, `area_text.*`, `zone_data.h`, `zone_text.*`, `recipe_data.h`, `recipe_text.*`, `quest_data.h`, `quest_text.*` (areas, weather zones, crafting recipes and quests as content), `knowledge_data.h`, `knowledge_text.*` and `knowledge_talk.*` (what the NPCs know, and which answer fits what was said), `game_tables.*` (the small tables of `content/tables/`) |
| The pictures | `sprite_book.h/.cpp` (the folder `Resources/Sprites`: parts, stages, variants, characters, and what each is), `art_light.h` (what a picture can be to the light), `sprite_numbers.h/.cpp` (which number is for which picture, and which are free), `sprite_ids.h/.cpp` (from the names in the content files to numbers and back), `wire_sprites.h` (where the sprites stand in the server's messages), `sprite_change.h/.cpp` (adding, renaming and removing sprites, all of it or nothing), `char_motion.h` (which picture shows what of a character), `file_dialog.h/.cpp` (the system's file dialog, for Studio and Sprite Studio), `find_folder.h/.cpp` (the checkout's folders, wherever those two were started from, and the file for their settings), `ask_folder.h/.cpp` (the question for a folder that can't be found), `ui_window.h/.cpp` (their window from its opening to its end, and why it could not be opened), `ui_frame.h/.cpp` (what their windows do in every frame) |
| Studio and the player commands | `labels.h/.cpp` and `driver_info.py` (the names Studio shows), `player_fields.h` (what of a player can be set from outside), `login_file.h` (a player's login file) |
| For tests | `tests/ui_screen.h/.cpp` (a window of Studio or Sprite Studio on a screen that isn't there: finds a widget by the words on it, clicks and types), `tests/sprite_folder.h` (a folder of sprites a test makes itself) |
| `third_party/nanopb` | the vendored runtime of the protocol library ([README](third_party/nanopb/README.md)) |

The server reads and writes the content files with the same code Studio uses, so the editor and
`dump-content` / `load-content` cannot disagree about the format.

## Credit and licence

This folder is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](../Server/LICENSE.MD) asks.
