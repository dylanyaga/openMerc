/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The content files of a directory (content.h says which), read and checked as a whole before load_content() changes
 * anything in the world.
 */
#ifndef OPENMERC_CONTENT_FILES_H
#define OPENMERC_CONTENT_FILES_H

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Common/area_data.h"
#include "Common/content_read.h"
#include "Common/game_tables.h"
#include "Common/knowledge_data.h"
#include "Common/sprite_ids.h"
#include "core/server.h"
#include "game/quests/quest_book.h"
#include "game/world/recipes.h"
#include "game/world/sprite_table.h"
#include "game/world/zones.h"

inline constexpr int CHUNK = CHUNK_TILES;
inline constexpr int CHUNKS_X = MAPX / CHUNK, CHUNKS_Y = MAPY / CHUNK;

/* the .toml files of each kind, in a folder of their own */
inline constexpr const char *CONTENT_FOLDERS[] = {"char_templates", "npcs",  "item_templates", "items",     "map",
                                                  "recipes",        "zones", "quests",         "knowledge", "tables"};

/* The folder of sprites that goes with a folder of content: the one server.conf names (sprites), else sprites/ beside the
   content, else where the source tree has it. Empty: there is none. */
std::filesystem::path sprites_folder(const std::filesystem::path &content);

/* the legend of the folder with the map's files; without one it is empty. False: it cannot be read. */
bool read_map_legend(const std::filesystem::path &dir, MapLegend &legend, std::string &err);

struct ContentFiles {
    /* all of them; false with the reason ("<file>: <why>") when one cannot be loaded */
    bool read(const std::filesystem::path &dir, std::string &err);

    std::map<size_t, struct character> char_templates; /* the placed NPCs too, under their numbers */
    std::map<size_t, struct item> item_templates, items;
    std::map<size_t, std::filesystem::path> item_files; /* where each placed item came from, for messages */
    std::map<size_t, std::vector<ChunkTile>> chunks;    /* by chunk number: row by row */
    Recipes recipes;
    Zones zones;
    QuestBook quests;
    Knowledge knowledge;
    GameTables tables;
    std::optional<SpriteTable> sprites;     /* none: no folder of them was found, the world keeps the ones it knows */
    std::optional<std::vector<Area>> areas; /* none: a folder without areas.toml leaves the areas as they are */

  private:
    /* those of the folder, or else of the world */
    const SpriteTable &known_sprites() const;
    bool read_sprites(const std::filesystem::path &dir, std::string &err);
    bool read_templates(const std::filesystem::path &dir, std::string &err);
    bool read_npcs(const std::filesystem::path &dir, std::string &err);
    bool read_items(const std::filesystem::path &dir, std::string &err);
    bool read_map(const std::filesystem::path &dir, std::string &err);
    bool check_loose(std::string &err) const;
    bool read_recipes(const std::filesystem::path &dir, std::string &err);
    bool read_zones(const std::filesystem::path &dir, std::string &err);
    bool read_areas(const std::filesystem::path &file, std::string &err);
    bool read_quests(const std::filesystem::path &dir, std::string &err);
    bool read_knowledge(const std::filesystem::path &dir, std::string &err);
    bool read_tables(const std::filesystem::path &dir, std::string &err);
};

/* What lies on the ground but is the world's, never content: a tombstone (it holds a dead character's
   belongings), and whatever can be taken and lies in a no-despawn place (it is where players leave things) */
bool is_loose(const struct item &x, unsigned long long tile_flags);

#endif
