/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/kind_draft.h"

#include <algorithm>
#include <bit>
#include "Common/flags.h"
#include "Common/placed_item.h"
#include "world/item_draft.h"
#include "world/loot.h"
#include "world/mine_walls.h"
#include "world/record_file.h"
#include "world/spawners.h"

TomlTable kind_draft(const MapData &map, int base)
{
    TomlTable out = map.item_templates[(size_t)base].table;
    const SpawnerKind *k = spawner_kind((int)table_int(out, "driver"));

    for (int i = 0; k && i < k->slot_count; i++) {
        if (k->slots[i].kind == SlotKind::Runtime) {
            set_item_slot(out, (size_t)k->slots[i].slot, 0);
        }
    }
    set_mine_walls(out, {});
    return out;
}

std::vector<std::string> kind_draft_problems(const MapData &map, const TomlTable &fields)
{
    const bool spawner = spawner_kind((int)table_int(fields, "driver")) != nullptr;
    std::vector<std::string> out = spawner ? spawner_problems(map, fields) : loot_problems(map, fields);

    add_look_problems(fields, out);
    return out;
}

int kind_for_draft(const MapData &map, const TomlTable &fields)
{
    int best = -1, fewest = 0;

    if (table_int(fields, "flags") & IF_TAKE) {
        return -1;
    }
    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];
        const uint32_t own = own_differences(fields, t.table);

        if (!t.deleted && !(own & OWN_SPRITE) && (best < 0 || std::popcount(own) < fewest) &&
            kinds_difference(fields, t.table).empty()) {
            best = (int)i;
            fewest = std::popcount(own);
        }
    }
    return best;
}

void take_own_values(TomlTable &record, const TomlTable &from)
{
    const auto take = [&](const char *key) {
        if (const TomlValue *v = table_find(from, key)) {
            table_set(record, key, *v);
        } else {
            std::erase_if(record, [key](const auto &kv) { return kv.first == key; });
        }
    };

    for (const OwnField &f : OWN_FIELDS) {
        take(f.column);
    }
    take("data");
}
