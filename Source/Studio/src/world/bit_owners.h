/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Poles and shrines are remembered by a bit each in the player's record. What can be wrong with it is the same for
   both: no bit, several, or one that another has too. */
#ifndef STUDIO_BIT_OWNERS_H
#define STUDIO_BIT_OWNERS_H

#include <map>
#include <string>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

inline std::string bit_text(int bit)
{
    return bit >= 0 ? "bit " + std::to_string(bit) : bit == -1 ? "no bit" : "several bits";
}

/* every placed item of the family as an Info {item, bit, problem}, its bit read by bit_of (-1 none, -2 several) */
template <class Info>
std::vector<Info> bit_owners(const MapData &map, ItemFamily family, int (*bit_of)(const TomlTable &))
{
    using Problem = decltype(Info::problem);
    std::vector<Info> out;
    std::map<int, int> uses;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || family_of(it.table) != family) {
            continue;
        }
        Info o;

        o.item = (int)i;
        o.bit = bit_of(it.table);
        uses[o.bit]++;
        out.push_back(o);
    }
    for (Info &o : out) {
        o.problem = o.bit == -1       ? Problem::NoBit
                    : o.bit == -2     ? Problem::ManyBits
                    : uses[o.bit] > 1 ? Problem::SharedBit
                                      : Problem::None;
    }
    return out;
}

#endif
