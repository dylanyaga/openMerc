/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/spawner_draft.h"

#include "world/item_draft.h"
#include "world/record_file.h"

TomlTable spawner_draft(const MapData &map, int base)
{
    TomlTable out = map.item_templates[(size_t)base].table;
    const SpawnerKind *k = spawner_kind((int)table_int(out, "driver"));

    if (!k) {
        return out;
    }
    for (int i = 0; i < k->slot_count; i++) {
        if (k->slots[i].kind == SlotKind::Runtime) {
            set_item_slot(out, (size_t)k->slots[i].slot, 0);
        }
    }
    if (k->position_slot >= 0) {
        for (size_t slot = (size_t)k->position_slot; slot < ITEM_SLOTS; slot++) {
            set_item_slot(out, slot, 0);
        }
    }
    return out;
}

std::vector<std::string> draft_problems(const MapData &map, const TomlTable &fields)
{
    std::vector<std::string> out = spawner_problems(map, fields);

    add_look_problems(fields, out);
    return out;
}
