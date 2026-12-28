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
 * A small world for the tests of rules: everything in it is written down here, so no edit of the game's content
 * changes what a test sees. The map is grass (sprite 1008) but for a temple; the numbers are the ones the game's
 * content had, only so that they read alike.
 *
 *   491,504 .. 520,520   the temple: a floor of its own (100 + the column), walls round it, indoors; twelve candles
 *                        in it, an oracle at 505,512
 *   808,791              item 3, a fire in a bowl; a chair right of it at 810,791
 *   549,500              character 5, Geoffrey, who wears and sells things; 552,503 a guard, 556,506 a cat
 *   650..,635..665       two poles (bits 0, 1), three pentagrams (numbers 1, 2, 3), two shrines (bits 0, 1), a skull
 *   300,600 and 340,600  a ladder and a hole, each leading to the other
 *   quest 3              Geoffrey's: his ring (item 890), which a skeleton (kind 1024) has
 *   topic 4              what Geoffrey knows: the bank, and (at a level he has not) the temple
 *   600,620 and 700,620  portals: the first leads 20 tiles from the second, which leads back beside the first;
 *                        another at 681,621 leads away
 */
#ifndef STUDIO_VILLAGE_H
#define STUDIO_VILLAGE_H

#include "studio_test.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"

/* what somebody saves of it needs a name among the game's sprites: the fire's */
inline const std::map<int, std::string> VILLAGE_SPRITES = {{16510, "things/lamps/fire_bowl.lit.1"}};
inline SpriteIds village_ids()
{
    static const NumberedSprites sprites = [] {
        NumberedSprites s;
        std::string err;

        REQUIRE_MESSAGE(s.load(GFX, err, VILLAGE_SPRITES), err);
        return s;
    }();

    return ids_in(sprites);
}

/* the table of a record written as its file holds it */
inline TomlTable record(const std::string &text)
{
    TomlTable t;
    std::string err;

    REQUIRE_MESSAGE(toml_parse(text, t, err), err);
    return t;
}

inline int village_template(MapData &map, int number, const std::string &fields)
{
    ItemTemplate t;

    t.number = number;
    t.table = record("used = 1\n" + fields);
    t.name = table_string(t.table, "name");
    t.file = content_file_name(4, number, t.name);
    map.item_schema.sort(t.table);
    map.item_templates.push_back(t);
    return (int)map.item_templates.size() - 1;
}

/* a placed item: the template's fields, its place, and `more` */
inline int village_item(MapData &map, int number, int tmpl, int x, int y, const std::string &more = "")
{
    const int t = template_index(map, tmpl);
    PlacedItem it;

    REQUIRE(t >= 0);
    it.table = map.item_templates[(size_t)t].table;
    for (const auto &kv : record("x = " + std::to_string(x) + "\ny = " + std::to_string(y) + "\n" + more)) {
        table_set(it.table, kv.first, kv.second);
    }
    table_set(it.table, "temp", int_value(tmpl));
    map.item_schema.sort(it.table);
    it.own = own_differences(it.table, map.item_templates[(size_t)t].table);
    it.number = number;
    it.sync();
    it.file = content_file_name(6, number, it.name);
    map.items.push_back(it);
    map.link_item((int)map.items.size() - 1);
    return (int)map.items.size() - 1;
}

inline int village_npc(MapData &map, int number, const std::string &fields)
{
    Npc n;

    n.number = number;
    n.table = record("used = 1\n" + fields);
    n.comment = "# character template " + std::to_string(number);
    map.npc_schema.sort(n.table);
    n.sync();
    n.file = "char_templates/" + content_file_name(4, number, n.name);
    map.npcs.push_back(n);
    if (n.on_map()) {
        map.npc_at[(size_t)n.x + (size_t)n.y * MAP_SIZE] = (int)map.npcs.size() - 1;
    }
    return (int)map.npcs.size() - 1;
}

/* an NPC of the kind `kind` on tile (x, y), with the values of its own in `more` */
inline int village_placed_npc(MapData &map, int number, int kind, int x, int y, const std::string &more = "")
{
    const int k = map.npc_index(kind);
    std::string err;
    Npc n;

    REQUIRE(k >= 0);
    n.number = number;
    REQUIRE_MESSAGE(resolve_placed_npc(record("temp = " + std::to_string(kind) + "\nx = " + std::to_string(x) +
                                              "\ny = " + std::to_string(y) + "\n" + more),
                                       map.npcs[(size_t)k].table, n.table, n.own, err),
                    err);
    n.sync();
    n.file = "npcs/" + content_file_name(4, number, n.name);
    map.npcs.push_back(n);
    map.npc_at[(size_t)x + (size_t)y * MAP_SIZE] = (int)map.npcs.size() - 1;
    return (int)map.npcs.size() - 1;
}

/* fills an empty map with the village */
void village(MapData &map);

#endif
