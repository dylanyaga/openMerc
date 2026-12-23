/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A placed NPC as its content file (npcs/NNNN-name.toml) holds it: a kind (a character template, by number), a place,
   and the values of its own. Everything else is the kind's, so a change of the kind reaches all that are placed. The
   server's load-content and dump-content and Studio share the rule.

       temp                = 1243
       x                   = 550
       y                   = 542
       npc_rest_dir        = 2
       gold                = 22

   The place is always its own: where it stands (x, y), where it goes back to (`npc_rest_pos`, a map number: only when that
   is not where it stands), which way it looks there, the doors and lights it looks after and its patrol. A key of the
   other fields is its own, though it may say the same as the kind. The whole record respawns (CF_RESPAWN), which the
   kind itself does not. */
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "Common/placed.h"
#include "Common/toml.h"

/* the values a placed NPC may have of its own, each with its bit in the record's `own` */
inline constexpr OwnField NPC_OWN_FIELDS[] = {
        /* name and texts */
        {"name", 1u << 0},
        {"reference", 1u << 1},
        {"description", 1u << 2},
        {"npc_say_greeting", 1u << 3},
        {"npc_say_enemy", 1u << 4},
        {"npc_say_kill", 1u << 5},
        {"npc_say_death", 1u << 6},
        {"npc_say_rescue", 1u << 7},
        {"npc_say_guard_shout", 1u << 8},
        {"npc_say_warning", 1u << 9},
        {"npc_death_talk", 1u << 10},
        {"npc_talkative", 1u << 11},
        {"npc_knowledge", 1u << 12},
        {"npc_know_area", 1u << 13},
        {"npc_keyword", 1u << 14},
        {"npc_stop_keyword", 1u << 15},
        {"npc_stop_reply", 1u << 16},
        /* belongings */
        {"item", 1u << 17},
        {"worn", 1u << 18},
        {"gold", 1u << 19},
        {"npc_sale", 1u << 26}, /* what a merchant has for sale, always again */
        /* friends and enemies */
        {"group", 1u << 20},
        {"npc_help_group", 1u << 21},
        {"npc_attack_groups", 1u << 22},
        /* wandering */
        {"npc_random_walk", 1u << 23},
        {"npc_random_walk_distance", 1u << 24},
        {"npc_make_light", 1u << 25},
};

/* the bit of a field, 0 when it cannot be its own */
constexpr uint32_t npc_own_bit(std::string_view column)
{
    for (const OwnField &f : NPC_OWN_FIELDS) {
        if (column == f.column) {
            return f.bit;
        }
    }
    return 0;
}

/* a field of the place: always the NPC's own, never the kind's */
bool npc_place_field(const std::string &column);

/* The whole record of a placed NPC from its file's table and its kind's record, and which values are its own. False with
   the reason in `err`. */
bool resolve_placed_npc(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own,
                        std::string &err);

/* the other way: the file's table of a record; `own` as resolve_placed_npc gave it */
TomlTable placed_npc_table(const TomlTable &record, uint32_t own);

/* the bits of the values that may be an NPC's own and are different in the two records */
uint32_t npc_own_differences(const TomlTable &a, const TomlTable &b);

/* the first field that is different in the two records (of a kind or of a placed NPC) and is always the kind's */
std::string npc_kinds_difference(const TomlTable &a, const TomlTable &b);
