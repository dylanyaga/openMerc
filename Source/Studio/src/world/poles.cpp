/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/poles.h"

#include <algorithm>
#include <map>

int pole_bit(const TomlTable &item)
{
    int found = -1;

    for (size_t w = 0; w < POLE_WORDS; w++) {
        const uint32_t word = (uint32_t)item_slot(item, w);

        for (int b = 0; b < 32; b++) {
            if (word & (1u << b)) {
                if (found != -1) {
                    return -2;
                }
                found = (int)w * 32 + b;
            }
        }
    }
    return found;
}

void set_pole_bit(TomlTable &item, int bit)
{
    for (size_t w = 0; w < POLE_WORDS; w++) {
        set_item_slot(item, w, 0);
    }
    if (bit >= 0 && bit < POLE_BITS) {
        set_item_slot(item, (size_t)bit / 32, (int64_t)1 << (bit % 32));
    }
}

std::string pole_name(int bit)
{
    std::string name = "Explotation Point ";

    for (int w = 0; w < bit / 32; w++) {
        name += "0/";
    }
    return name + std::to_string((int64_t)1 << (bit % 32));
}

int64_t pole_least(int64_t average)
{
    return average / 2;
}

int64_t pole_most(int64_t average)
{
    const int64_t most = average / 2 + (average > 0 ? average - 1 : 0); /* RANDOM(average) is below average */

    return most + most / 10;
}

const char *pole_problem_text(PoleProblem p)
{
    switch (p) {
    case PoleProblem::None:
        return "";
    case PoleProblem::NoBit:
        return "it holds no bit: nothing is remembered, so it pays out every time";
    case PoleProblem::ManyBits:
        return "it holds several bits: it counts as several poles at once";
    case PoleProblem::SharedBit:
        return "another pole has the same bit: using one counts as using the other";
    case PoleProblem::NoExp:
        return "it gives no experience";
    }
    return "";
}

std::vector<PoleInfo> poles(const MapData &map)
{
    std::vector<PoleInfo> out;
    std::map<int, int> uses;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || family_of(it.table) != ItemFamily::Pole) {
            continue;
        }
        PoleInfo p;

        p.item = (int)i;
        p.bit = pole_bit(it.table);
        p.exp = pole_exp(it.table);
        if (p.bit >= 0) {
            uses[p.bit]++;
        }
        out.push_back(p);
    }
    for (PoleInfo &p : out) {
        if (p.bit == -1) {
            p.problem = PoleProblem::NoBit;
        } else if (p.bit == -2) {
            p.problem = PoleProblem::ManyBits;
        } else if (uses[p.bit] > 1) {
            p.problem = PoleProblem::SharedBit;
        } else if (p.exp <= 0) {
            p.problem = PoleProblem::NoExp;
        }
    }
    return out;
}

int next_free_pole_bit(const MapData &map)
{
    std::vector<bool> taken(POLE_BITS, false);
    auto note = [&](const TomlTable &t) {
        if (family_of(t) != ItemFamily::Pole) {
            return;
        }
        for (size_t w = 0; w < POLE_WORDS; w++) {
            for (int b = 0; b < 32; b++) {
                if ((uint32_t)item_slot(t, w) & (1u << b)) {
                    taken[w * 32 + (size_t)b] = true;
                }
            }
        }
    };

    for (const PlacedItem &it : map.items) {
        if (!it.deleted) {
            note(it.table);
        }
    }
    for (const ItemTemplate &t : map.item_templates) {
        if (!t.deleted) {
            note(t.table);
        }
    }
    for (int b = 0; b < POLE_BITS; b++) {
        if (!taken[(size_t)b]) {
            return b;
        }
    }
    return -1;
}
