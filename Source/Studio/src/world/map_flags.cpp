/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/map_flags.h"

#include <cstring>
#include "Common/flags.h"

namespace {

/* the colour a flag is tinted with on the map */
struct Colour {
    const char *name;
    unsigned char r, g, b;
};

const Colour COLOURS[] = {{"MOVEBLOCK", 230, 50, 50}, {"SIGHTBLOCK", 160, 60, 220}, {"INDOORS", 60, 100, 240},
                          {"UWATER", 40, 210, 230},   {"NOLAG", 150, 150, 150},     {"NOMONST", 60, 200, 70},
                          {"BANK", 240, 220, 40},     {"TAVERN", 240, 150, 40},     {"NOMAGIC", 190, 90, 240},
                          {"DEATHTRAP", 200, 0, 0},   {"ARENA", 250, 120, 190},     {"NOEXPIRE", 160, 235, 140},
                          {"NOFIGHT", 30, 170, 160},  {"SURFACE", 200, 160, 100}};

FlagInfo make(int bit, const char *name, const char *meaning)
{
    for (const Colour &c : COLOURS) {
        if (!strcmp(c.name, name)) {
            return {bit, name, meaning, c.r, c.g, c.b};
        }
    }
    return {bit, name, meaning, 200, 200, 200}; /* a flag added to the list without a colour here */
}

} // namespace

#define X(name, bit, meaning) make(bit, #name, meaning),
const std::vector<FlagInfo> &map_flag_table()
{
    static const std::vector<FlagInfo> table = {MAP_FLAG_LIST(X)};
    return table;
}
#undef X

std::string flag_names(uint32_t flags)
{
    std::string s;

    for (int bit = 0; bit < 32; bit++) {
        if (!(flags & (1u << bit))) {
            continue;
        }
        const char *name = nullptr;

        for (const FlagInfo &f : map_flag_table()) {
            if (f.bit == bit) {
                name = f.name;
            }
        }
        if (!s.empty()) {
            s += ", ";
        }
        s += name ? std::string(name) : "bit " + std::to_string(bit);
    }
    return s;
}

bool is_tree_sprite(int sprite)
{
    switch (sprite) {
    case 320:
    case 356:
    case 358:
    case 360:
    case 362: /* palms */
    case 1238:
    case 884:
    case 1112:
    case 880: /* round trees */
    case 1240:
    case 882:
    case 1114: /* conifers */
    case 1116: /* bare */
        return true;
    }
    return false;
}

bool is_wall(int object_sprite, uint32_t tile_flags)
{
    return object_sprite && (tile_flags & 2) && !is_tree_sprite(object_sprite);
}

bool hides_with_walls(int object_sprite, uint32_t tile_flags)
{
    return is_wall(object_sprite, tile_flags) || is_tree_sprite(object_sprite);
}
