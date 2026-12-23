/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/placed_npc.h"

#include "Common/flags.h"
#include "Common/record_fields.h"
#include "Common/world_limits.h"

namespace {

const char *const REST_POS = "npc_rest_pos";

const char *const PLACE[] = {"temp",
                             "x",
                             "y",
                             REST_POS,
                             "npc_rest_dir",
                             "npc_doors_to_close",
                             "npc_lights_to_keep",
                             "npc_patrol_stops",
                             "npc_patrol_rest"};

const PlacedRule NPC_RULE = {character_record, PLACE, NPC_OWN_FIELDS, "",
                             "a placed NPC has this from its kind (its own are its place, name and texts, belongings, "
                             "friends and enemies, and whether it wanders)"};

/* the map number of where the NPC stands */
int64_t own_tile(const TomlTable &t)
{
    return placed_value(t, "x").integer + placed_value(t, "y").integer * MAPX;
}

/* the record as its kind has the flags: respawning comes with being placed */
TomlTable without_respawn(TomlTable t)
{
    set_placed_value(t, "flags", placed_number(placed_value(t, "flags").integer & ~(int64_t)CF_RESPAWN));
    return t;
}

} // namespace

bool npc_place_field(const std::string &column)
{
    return NPC_RULE.is_place(column);
}

bool resolve_placed_npc(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own,
                        std::string &err)
{
    TomlTable whole;

    if (!NPC_RULE.fill(file, kind, whole, own, err)) {
        return false;
    }
    if (!toml_find(file, REST_POS)) {
        set_placed_value(whole, REST_POS, placed_number(own_tile(file)));
    }
    set_placed_value(whole, "flags", placed_number(placed_value(whole, "flags").integer | (int64_t)CF_RESPAWN));
    return NPC_RULE.finish(whole, record, err);
}

TomlTable placed_npc_table(const TomlTable &record, uint32_t own)
{
    TomlTable from = record;
    const int64_t rest = placed_value(record, REST_POS).integer;
    TomlTable out;

    if (rest == own_tile(record)) {
        set_placed_value(from, REST_POS, placed_number(0));
    }
    out = NPC_RULE.table(from, own);
    if (rest == 0) { /* it goes back to nowhere, which is not the same as no word about it */
        out.insert(out.begin() + 3, {REST_POS, placed_number(0)});
    }
    return out;
}

uint32_t npc_own_differences(const TomlTable &a, const TomlTable &b)
{
    return NPC_RULE.own_differences(a, b);
}

std::string npc_kinds_difference(const TomlTable &a, const TomlTable &b)
{
    return NPC_RULE.kinds_difference(without_respawn(a), without_respawn(b));
}
