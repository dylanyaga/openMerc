/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The world's map as the editor holds it: loaded from the server's content files
   (Server/content: the map, items and zones folders). */
#ifndef STUDIO_MAP_DATA_H
#define STUDIO_MAP_DATA_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "Common/flags.h"
#include "Common/world_limits.h"
#include "Common/area_data.h"
#include "Common/game_tables.h"
#include "Common/knowledge_data.h"
#include "Common/quest_data.h"
#include "Common/recipe_data.h"
#include "Common/sprite_ids.h"
#include "Common/zone_data.h"
#include "Common/toml.h"
#include "world/item_family.h"
#include "world/record_file.h"

constexpr int MAP_SIZE = MAPX; /* tiles per side: the map is square */
constexpr int CHUNK = 32;      /* tiles per chunk side */

struct Tile {
    int sprite = 0;                  /* floor */
    int fsprite = 0;                 /* foreground object */
    uint16_t zone = 0;               /* weather zone, 0 = none */
    int decor = 0;                   /* decoration drawn over the foreground, 0 = none */
    int8_t decor_x = 0, decor_y = 0; /* how far it is moved from the tile's own place: pixels right and down */
    int8_t item_x = 0, item_y = 0;   /* the same for whatever item is on the tile (on a table: up) */
    uint32_t flags = 0;              /* bits 0-31 */

    bool operator==(const Tile &) const = default;
};

struct PlacedItem {
    int x = 0, y = 0;
    int number = 0; /* the file's number: the item's number in the world */
    int sprite = 0; /* sprite[0] */
    std::string name;
    ItemFamily family = ItemFamily::Plain; /* what its driver makes it (item_family.h) */
    int next = -1;                         /* the next item on the same tile */
    TomlTable table;      /* every field, in the file's order: its kind's, and on top the values of its own */
    uint32_t own = 0;     /* which values are its own (Common/placed_item.h); without a kind (temp 0) all are */
    std::string file;     /* the file it was read from or last saved to, relative to items/; empty = none yet */
    bool deleted = false; /* removed in the editor: its file goes at the next save */

    /* x, y, sprite, name and family from the table: after every change of it */
    void sync();
};

/* an item template (item_templates/NNNN-name.toml): a kind of thing. A placed item has everything but its own values
   from it. */
struct ItemTemplate {
    int number = 0;
    std::string name;
    TomlTable table;
    std::string file; /* the file it was read from or last saved to, relative to item_templates/; empty = none yet */
    bool deleted = false; /* the placeholder of a new template that was undone: its file goes at the next save */
};

/* a character as the content knows them, in two folders that share the numbers. char_templates/: a kind of NPC, a class
   of player, or one the game calls up. npcs/: a placed NPC, which has everything but its place and its own values from
   its kind (Common/placed_npc.h). */
struct Npc {
    int number = 0;
    std::string name;
    int x = 0, y = 0; /* 0, 0: not on the map */
    int sprite = 0;   /* the base sprite; the picture seen is sprite + the direction's offset */
    int dir = 0;
    std::string comment;  /* the file's first line */
    TomlTable table;      /* every field, in the file's order: its kind's, and on top the values of its own */
    uint32_t own = 0;     /* a placed NPC: which values are its own (Common/placed_npc.h) */
    std::string file;     /* the file it was read from or last saved to, with its folder; empty = none yet */
    bool deleted = false; /* removed in the editor: its file goes at the next save */

    /* x, y, sprite, dir and name from the table */
    void sync();
    /* the number of the kind a placed NPC follows; 0 = it is no placed NPC */
    int kind() const
    {
        return (int)table_int(table, "temp");
    }
    /* an NPC stands on the map: it has a place and respawns there (the server makes the character from its record at
       that place). Any other template is only a template. */
    bool on_map() const
    {
        return !deleted && (flags() & (int64_t)CF_RESPAWN) && x > 0 && y > 0 && x < MAP_SIZE && y < MAP_SIZE;
    }
    int64_t flags() const
    {
        return table_int(table, "flags");
    }
    /* the direction the NPC is seen standing in game: the server starts every character facing down and an idle one
       turns to its npc_rest_dir (the template's `dir` is overwritten at spawn); none set = it stays facing down */
    int standing_dir() const
    {
        const int64_t d = table_int(table, "npc_rest_dir");
        return d >= 1 && d <= 8 ? (int)d : 4;
    }
};

/* the sprite offset of a character standing still, by the server's direction (DX_*) */
int idle_sprite_offset(int dir);
/* the picture of an NPC standing still, facing its way; 0 = it has none */
int npc_sprite(const Npc &n);

struct MapData {
    std::vector<Tile> tiles;       /* MAP_SIZE * MAP_SIZE, index x + y * MAP_SIZE */
    std::vector<PlacedItem> items; /* every placed item */
    std::vector<int> first_item;   /* per tile: index into items, -1 = none */
    int loose_items = 0;           /* the items players can pick up that were not loaded (see load) */
    int loose_top = 0;             /* the highest number among them */
    std::map<int, Zone> zones;     /* by number: name, effects and climate (Common/zone_data.h) */
    std::vector<ItemTemplate> item_templates;
    std::vector<Area> areas; /* the named areas: areas.toml, or the game's table when the folder has none */
    bool areas_from_file = false;
    Recipes recipes;                     /* the crafting books and the soulstone equipment (Common/recipe_data.h) */
    std::map<int, Quest> quests;         /* by number (Common/quest_data.h) */
    Knowledge knowledge;                 /* what the NPCs answer, the riddles, the switches' notes */
    GameTables tables;                   /* the small tables (content/tables/): only read here */
    std::vector<Npc> npcs;               /* every character template; the ones with a place are on the map */
    std::vector<int> npc_at;             /* per tile: index into npcs, -1 = none */
    Schema item_schema{item_record};     /* the fields of an item record */
    Schema npc_schema{character_record}; /* the fields of a character template */
    MapLegend legend;                    /* the numbers the map's files have for their sprites */
    int chunk_files = 0;
    double load_seconds = 0;

    MapData() : tiles((size_t)MAP_SIZE * MAP_SIZE), first_item((size_t)MAP_SIZE * MAP_SIZE, -1)
    {}

    static bool inside(int x, int y)
    {
        return x >= 0 && y >= 0 && x < MAP_SIZE && y < MAP_SIZE;
    }
    const Tile &at(int x, int y) const
    {
        return tiles[(size_t)x + (size_t)y * MAP_SIZE];
    }
    int item_at(int x, int y) const
    {
        return first_item[(size_t)x + (size_t)y * MAP_SIZE];
    }

    /* the placed items made from item template `number`, as indices into items, in their order */
    std::vector<int> placed_of(int number) const;
    /* the placed NPCs of the kind `number`, as indices into npcs */
    std::vector<int> placed_npcs_of(int number) const;
    /* the character with this number, as index into npcs; -1 = there is none */
    int npc_index(int number) const;

    /* keeps each tile's chain of items right when an item is added to or taken off its tile */
    void link_item(int index);
    void unlink_item(int index);

    /* reads <dir>/map, items and zones, whose files name their sprites; false with a message naming the file */
    bool load(const std::string &dir, const SpriteIds &ids, std::string &err);
};

/* whether every sprite a file of the content folder names is there (one that is no record or legend names none);
   false with the reason */
bool names_known_sprites(const std::string &file, const SpriteIds &ids, std::string &err);

/* the sprites the map uses as floor, as object and as decoration, the most used first */
struct SpriteUse {
    int sprite;
    int count;
};
void sprite_usage(const MapData &map, std::vector<SpriteUse> &floors, std::vector<SpriteUse> &fsprites,
                  std::vector<SpriteUse> &decors);

#endif
