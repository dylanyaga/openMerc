/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/loot_draft.h"

#include "world/item_draft.h"
#include "world/record_file.h"

TomlTable loot_draft(const MapData &map, int base)
{
    TomlTable out = map.item_templates[(size_t)base].table;
    const LootKind *k = loot_kind((int)table_int(out, "driver"));

    if (k && k->walls_slot >= 0) {
        for (size_t slot = (size_t)k->walls_slot; slot < ITEM_SLOTS; slot++) {
            set_item_slot(out, slot, 0);
        }
    }
    return out;
}

std::vector<std::string> loot_draft_problems(const MapData &map, const TomlTable &fields)
{
    std::vector<std::string> out = loot_problems(map, fields);

    add_look_problems(fields, out);
    return out;
}
