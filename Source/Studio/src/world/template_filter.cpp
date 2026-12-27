/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/template_filter.h"

#include <algorithm>
#include <cstring>
#include "Common/flags.h"
#include "Common/labels.h"
#include "world/list_order.h"
#include "world/record_file.h"
#include "world/text_search.h"

namespace {

bool monster_sprite(int sprite)
{
    return sprite == 12240 || sprite == 18384 || sprite == 21456;
}

bool generic_name(const std::string &name)
{
    for (const char *g : label_generic_names) {
        if (name == g) {
            return true;
        }
    }
    return false;
}

} // namespace

const char *char_group_name(CharGroup g)
{
    static const char *const names[CHAR_GROUPS] = {"all",  "monsters",          "Not monsters", "Named people",
                                                   "good", "Placed on the map", "None placed"};

    return names[(int)g];
}

bool in_char_group(const Npc &n, CharGroup g, bool placed)
{
    switch (g) {
    case CharGroup::All:
        return true;
    case CharGroup::Monsters:
        return monster_sprite(n.sprite);
    case CharGroup::NonMonsters:
        return (table_int(n.table, "kindred") & KIN_MONSTER) == 0;
    case CharGroup::Named:
        return !monster_sprite(n.sprite) && n.sprite != 14288 && n.sprite != 31696 && !generic_name(n.name);
    case CharGroup::Good:
        return !monster_sprite(n.sprite) && table_int(n.table, "alignment") >= 0;
    case CharGroup::Placed:
        return placed;
    case CharGroup::Unplaced:
        return !placed;
    }
    return true;
}

std::vector<int> drivers_in_use(const std::vector<ItemTemplate> &templates)
{
    std::vector<int> out;

    for (const ItemTemplate &t : templates) {
        const int d = (int)table_int(t.table, "driver");

        if (d && std::find(out.begin(), out.end(), d) == out.end()) {
            out.push_back(d);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
