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

#include <cctype>
#include "world/record_file.h"

namespace {

constexpr int64_t MOVEBLOCK_BIT = 1;

} // namespace

std::vector<int> spawner_bases(const MapData &map, int driver_nr)
{
    std::vector<int> out;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (!t.deleted && table_int(t.table, "driver") == driver_nr) {
            out.push_back((int)i);
        }
    }
    return out;
}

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

void set_draft_text(TomlTable &fields, const std::string &name, const std::string &description)
{
    std::string reference = name;

    for (char &c : reference) {
        c = (char)std::tolower((unsigned char)c);
    }
    table_set(fields, "name", string_value(name));
    table_set(fields, "reference", string_value(reference));
    table_set(fields, "description", string_value(description));
}

bool draft_blocks(const TomlTable &fields)
{
    return table_int(fields, "flags") & MOVEBLOCK_BIT;
}

void set_draft_blocks(TomlTable &fields, bool blocks)
{
    const int64_t flags = table_int(fields, "flags");

    table_set(fields, "flags", int_value(blocks ? flags | MOVEBLOCK_BIT : flags & ~MOVEBLOCK_BIT));
}

std::vector<std::string> draft_problems(const MapData &map, const TomlTable &fields)
{
    std::vector<std::string> out = spawner_problems(map, fields);

    if (table_string(fields, "name").empty()) {
        out.push_back("it needs a name");
    }
    if (table_first(fields, "sprite") <= 0) {
        out.push_back("it needs a picture");
    }
    return out;
}
