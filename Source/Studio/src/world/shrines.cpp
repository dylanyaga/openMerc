/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/shrines.h"

#include <algorithm>
#include <map>

int shrine_bit(const TomlTable &item)
{
    const uint32_t word = (uint32_t)item_slot(item, SHRINE_BIT_SLOT);

    if (word == 0) {
        return -1;
    }
    if (word & (word - 1)) {
        return -2;
    }
    int b = 0;

    while (!(word & (1u << b))) {
        b++;
    }
    return b;
}

void set_shrine_bit(TomlTable &item, int bit)
{
    set_item_slot(item, SHRINE_BIT_SLOT, bit >= 0 && bit < SHRINE_BITS ? (int64_t)1 << bit : 0);
}

const char *shrine_problem_text(ShrineProblem p)
{
    switch (p) {
    case ShrineProblem::None:
        return "";
    case ShrineProblem::NoBit:
        return "it holds no bit: visiting it never counts as a new shrine";
    case ShrineProblem::ManyBits:
        return "it holds several bits: one visit counts as several shrines";
    case ShrineProblem::SharedBit:
        return "another shrine has the same bit: visiting one counts as visiting the other";
    }
    return "";
}

std::vector<ShrineInfo> shrines(const MapData &map)
{
    std::vector<ShrineInfo> out;
    std::map<int, int> uses;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || family_of(it.table) != ItemFamily::Shrine) {
            continue;
        }
        ShrineInfo s;

        s.item = (int)i;
        s.bit = shrine_bit(it.table);
        if (s.bit >= 0) {
            uses[s.bit]++;
        }
        out.push_back(s);
    }
    for (ShrineInfo &s : out) {
        s.problem = s.bit == -1       ? ShrineProblem::NoBit
                    : s.bit == -2     ? ShrineProblem::ManyBits
                    : uses[s.bit] > 1 ? ShrineProblem::SharedBit
                                      : ShrineProblem::None;
    }
    return out;
}

int next_free_shrine_bit(const MapData &map)
{
    uint32_t taken = 0;

    for (const PlacedItem &it : map.items) {
        if (!it.deleted && family_of(it.table) == ItemFamily::Shrine) {
            taken |= (uint32_t)item_slot(it.table, SHRINE_BIT_SLOT);
        }
    }
    for (const ItemTemplate &t : map.item_templates) {
        if (!t.deleted && family_of(t.table) == ItemFamily::Shrine) {
            taken |= (uint32_t)item_slot(t.table, SHRINE_BIT_SLOT);
        }
    }
    for (int b = 0; b < SHRINE_BITS; b++) {
        if (!(taken & (1u << b))) {
            return b;
        }
    }
    return -1;
}

const char *facing_name(Facing f)
{
    switch (f) {
    case Facing::North:
        return "North";
    case Facing::East:
        return "East";
    case Facing::South:
        return "South";
    case Facing::West:
        return "West";
    }
    return "";
}

namespace {

constexpr uint32_t MOVEBLOCK = 1, SIGHTBLOCK = 2, INDOORS = 4;
/* the other two bits the existing shrines' door tiles carry (measured: every door tile is 0x18) */
constexpr uint32_t DOOR_TILE_BITS = 0x18;

/* the room with its door in the north wall, from the shrine's tile (0, 0): walls x -3..3 at y -4 (the door in the
   middle) and y 1, at x -3 and 3 between; the floor x -2..2, y -3..0 */
void north_room(std::vector<ShrineTile> &tiles, std::vector<ShrineItem> &items)
{
    for (int y = -4; y <= 1; y++) {
        for (int x = -3; x <= 3; x++) {
            const bool wall = y == -4 || y == 1 || x == -3 || x == 3;

            if (x == 0 && y == -4) {
                tiles.push_back({x, y, SHRINE_FLOOR, 0, DOOR_TILE_BITS | INDOORS, MOVEBLOCK | SIGHTBLOCK});
            } else if (wall) {
                tiles.push_back({x, y, 0, SHRINE_WALL, MOVEBLOCK | SIGHTBLOCK | INDOORS, 0});
            } else {
                tiles.push_back({x, y, SHRINE_FLOOR, 0, INDOORS, MOVEBLOCK | SIGHTBLOCK});
            }
        }
    }
    items.push_back({0, 0, ShrineItem::Role::Shrine});
    items.push_back({0, -4, ShrineItem::Role::Door});
    items.push_back({-2, 0, ShrineItem::Role::Candle});
    items.push_back({2, 0, ShrineItem::Role::Candle});
}

/* the north room turned so the door is on the side f: south mirrors it, west swaps the axes, east swaps and mirrors */
void turn(Facing f, int &x, int &y)
{
    const int ox = x, oy = y;

    switch (f) {
    case Facing::North:
        break;
    case Facing::South:
        y = -oy;
        break;
    case Facing::West:
        x = oy;
        y = ox;
        break;
    case Facing::East:
        x = -oy;
        y = ox;
        break;
    }
}

} // namespace

ShrineStamp shrine_stamp(Facing f)
{
    ShrineStamp s;

    north_room(s.tiles, s.items);
    s.x0 = s.y0 = 1000;
    s.x1 = s.y1 = -1000;
    for (ShrineTile &t : s.tiles) {
        turn(f, t.dx, t.dy);
        s.x0 = std::min(s.x0, t.dx);
        s.y0 = std::min(s.y0, t.dy);
        s.x1 = std::max(s.x1, t.dx);
        s.y1 = std::max(s.y1, t.dy);
    }
    for (ShrineItem &i : s.items) {
        turn(f, i.dx, i.dy);
    }
    return s;
}

std::string shrine_blocked(const MapData &map, const ShrineStamp &stamp, int x, int y)
{
    for (const ShrineTile &t : stamp.tiles) {
        const int tx = x + t.dx, ty = y + t.dy;

        if (!MapData::inside(tx, ty) || (tx == 0 && ty == 0)) {
            return "the room would leave the map";
        }
        const int it = map.item_at(tx, ty);

        if (it >= 0) {
            return "an item stands at " + std::to_string(tx) + "," + std::to_string(ty) + ": " +
                   map.items[(size_t)it].name;
        }
        const int npc = map.npc_at[(size_t)tx + (size_t)ty * MAP_SIZE];

        if (npc >= 0) {
            return "a character stands at " + std::to_string(tx) + "," + std::to_string(ty) + ": " +
                   map.npcs[(size_t)npc].name;
        }
    }
    return "";
}
