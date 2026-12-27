/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Seyan'Du shrines as a model without a window: each shrine owns one bit of the 32 a Seyan'Du's tally keeps
   (data slot 0), and the room they all stand in: a 7 by 6 block of walls round a 5 by 4 floor, a door of the
   Seyan'Du in the middle of one wall, the shrine against the wall opposite and a black candle two tiles to each side.
   The room is measured from the 21 shrines in the content; the four facings are that room turned. */
#ifndef STUDIO_SHRINES_H
#define STUDIO_SHRINES_H

#include <string>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

inline constexpr int SHRINE_BITS = 32;
inline constexpr size_t SHRINE_BIT_SLOT = 0;

/* the bit a shrine's item or template holds: 0..31, -1 when it holds none, -2 when it holds several */
int shrine_bit(const TomlTable &item);
void set_shrine_bit(TomlTable &item, int bit);

enum class ShrineProblem {
    None,
    NoBit,    /* no bit: visiting it never counts as a new shrine */
    ManyBits, /* several bits: one visit would count as several shrines */
    SharedBit /* another shrine has the same bit: visiting one counts as visiting the other */
};
const char *shrine_problem_text(ShrineProblem p);

struct ShrineInfo {
    int item; /* index into map.items */
    int bit;  /* see shrine_bit */
    ShrineProblem problem = ShrineProblem::None;
};
/* every shrine on the map, in item order */
std::vector<ShrineInfo> shrines(const MapData &map);
/* the smallest bit no placed shrine and no shrine template has, or -1 when all 32 are taken */
int next_free_shrine_bit(const MapData &map);

/* the side of the room the door is in, by the map's compass: a growing x is south, a growing y is east */
enum class Facing {
    North,
    East,
    South,
    West
};
inline constexpr int FACINGS = 4;
const char *facing_name(Facing f);

/* the item templates the room is made of (numbers in the content) */
inline constexpr int SHRINE_DOOR_TEMPLATE = 559;   /* the Seyan'Du door */
inline constexpr int SHRINE_CANDLE_TEMPLATE = 296; /* a black candle */
inline constexpr int SHRINE_FLOOR = 558, SHRINE_WALL = 556;
inline constexpr int SHRINE_SPRITE = 914, SHRINE_DOOR_SPRITE = 915, SHRINE_CANDLE_SPRITE = 460;

/* what the room does to one tile: the background (0 = the tile keeps its own), the foreground, the flags set and
   cleared. Offsets are from the tile the shrine stands on. */
struct ShrineTile {
    int dx, dy;
    int sprite;
    int fsprite;
    uint32_t set, clear;
};
struct ShrineItem {
    enum class Role {
        Shrine,
        Door,
        Candle
    };
    int dx, dy;
    Role role;
};
struct ShrineStamp {
    int x0, y0, x1, y1; /* the rectangle it covers, from the shrine's tile */
    std::vector<ShrineTile> tiles;
    std::vector<ShrineItem> items;
};
ShrineStamp shrine_stamp(Facing f);

/* why the room cannot be built with the shrine on (x, y): off the map, or an item or an NPC stands in the way;
   empty when it can */
std::string shrine_blocked(const MapData &map, const ShrineStamp &stamp, int x, int y);

#endif
