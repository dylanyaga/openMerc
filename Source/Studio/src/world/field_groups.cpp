/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/field_groups.h"

#include <cstring>

namespace {

struct Row {
    const char *key;
    FieldGroup group;
};

const Row ITEM_ROWS[] = {
        {"name", FieldGroup::Identity},
        {"reference", FieldGroup::Identity},
        {"description", FieldGroup::Identity},
        {"value", FieldGroup::Identity},
        {"min_rank", FieldGroup::Identity},
        {"sprite", FieldGroup::Look},
        {"sprite_override", FieldGroup::Look},
        {"status", FieldGroup::Look},
        {"alpha", FieldGroup::Look},
        {"tint", FieldGroup::Look},
        {"light", FieldGroup::Look},
        {"light_colour", FieldGroup::Look},
        {"driver", FieldGroup::WhatItDoes},
        {"data", FieldGroup::WhatItDoes},
        {"active", FieldGroup::WhatItDoes},
        {"duration", FieldGroup::WhatItDoes},
        {"power", FieldGroup::WhatItDoes},
        {"cost", FieldGroup::WhatItDoes},
        {"temp", FieldGroup::Identity},
        {"placement", FieldGroup::WhatItDoes},
        {"flags", FieldGroup::Flags},
        {"attrib", FieldGroup::Bonuses},
        {"hp", FieldGroup::Bonuses},
        {"endurance", FieldGroup::Bonuses},
        {"mana", FieldGroup::Bonuses},
        {"skill", FieldGroup::Bonuses},
        {"armor", FieldGroup::Bonuses},
        {"weapon", FieldGroup::Bonuses},
        {"gethit_dam", FieldGroup::Bonuses},
        {"max_age", FieldGroup::WearAndAge},
        {"current_age", FieldGroup::WearAndAge},
        {"max_damage", FieldGroup::WearAndAge},
        {"current_damage", FieldGroup::WearAndAge},
        {"damage_state", FieldGroup::WearAndAge},
        {"x", FieldGroup::Place},
        {"y", FieldGroup::Place},
        {"carried", FieldGroup::Place},
        {"used", FieldGroup::Place},
};

const Row CHARACTER_ROWS[] = {
        {"name", FieldGroup::Identity},
        {"reference", FieldGroup::Identity},
        {"description", FieldGroup::Identity},
        {"kindred", FieldGroup::Identity},
        {"monster_class", FieldGroup::Identity},
        {"alignment", FieldGroup::Identity},
        {"temp", FieldGroup::Identity},
        {"used", FieldGroup::Identity},
        {"sprite", FieldGroup::Look},
        {"sound", FieldGroup::Look},
        {"alpha", FieldGroup::Look},
        {"tint", FieldGroup::Look},
        {"light", FieldGroup::Look},
        {"dir", FieldGroup::Look},
        {"x", FieldGroup::Place},
        {"y", FieldGroup::Place},
        {"temple_x", FieldGroup::Place},
        {"temple_y", FieldGroup::Place},
        {"tavern_x", FieldGroup::Place},
        {"tavern_y", FieldGroup::Place},
        {"npc_rest_pos", FieldGroup::Place},
        {"npc_rest_dir", FieldGroup::Place},
        {"npc_rest_time", FieldGroup::Place},
        {"npc_respawn_minutes", FieldGroup::Place},
        {"npc_patrol_stops", FieldGroup::Place},
        {"npc_patrol_rest", FieldGroup::Place},
        {"npc_random_walk", FieldGroup::Place},
        {"npc_random_walk_distance", FieldGroup::Place},
        {"npc_doors_to_close", FieldGroup::Place},
        {"npc_lights_to_keep", FieldGroup::Place},
        {"npc_make_light", FieldGroup::Place},
        {"npc_daylight", FieldGroup::Place},
        {"attrib", FieldGroup::Stats},
        {"hp", FieldGroup::Stats},
        {"endurance", FieldGroup::Stats},
        {"mana", FieldGroup::Stats},
        {"skill", FieldGroup::Stats},
        {"a_hp", FieldGroup::Stats},
        {"a_end", FieldGroup::Stats},
        {"a_mana", FieldGroup::Stats},
        {"weapon_bonus", FieldGroup::Stats},
        {"armor_bonus", FieldGroup::Stats},
        {"armor", FieldGroup::Stats},
        {"weapon", FieldGroup::Stats},
        {"speed", FieldGroup::Stats},
        {"speed_mod", FieldGroup::Stats},
        {"mode", FieldGroup::Stats},
        {"points", FieldGroup::Stats},
        {"points_tot", FieldGroup::Stats},
        {"luck", FieldGroup::Stats},
        {"gethit_dam", FieldGroup::Stats},
        {"gethit_bonus", FieldGroup::Stats},
        {"light_bonus", FieldGroup::Stats},
        {"gold", FieldGroup::Inventory},
        {"item", FieldGroup::Inventory},
        {"worn", FieldGroup::Inventory},
        {"spell", FieldGroup::Inventory},
        {"citem", FieldGroup::Inventory},
        {"depot", FieldGroup::Inventory},
        {"depot_cost", FieldGroup::Inventory},
        {"depot_sold", FieldGroup::Inventory},
        {"npc_sale", FieldGroup::Inventory},
        {"npc_want_item", FieldGroup::Inventory},
        {"npc_give_item", FieldGroup::Inventory},
        {"npc_garbage", FieldGroup::Inventory},
        {"flags", FieldGroup::Flags},
        {"npc_talkative", FieldGroup::Speech},
        {"npc_keyword", FieldGroup::Speech},
        {"npc_stop_keyword", FieldGroup::Speech},
        {"npc_stop_reply", FieldGroup::Speech},
        {"npc_knowledge", FieldGroup::Speech},
        {"npc_know_area", FieldGroup::Speech},
        {"npc_death_talk", FieldGroup::Speech},
        {"group", FieldGroup::Behaviour},
        {"following", FieldGroup::Behaviour},
        {"follow_suspend", FieldGroup::Behaviour},
        {"sprite_override", FieldGroup::Runtime},
        {"player", FieldGroup::Runtime},
        {"pass1", FieldGroup::Runtime},
        {"pass2", FieldGroup::Runtime},
        {"passwd_hash", FieldGroup::Runtime},
        {"addr", FieldGroup::Runtime},
        {"creation_date", FieldGroup::Runtime},
        {"login_date", FieldGroup::Runtime},
        {"logout_date", FieldGroup::Runtime},
        {"current_online_time", FieldGroup::Runtime},
        {"total_online_time", FieldGroup::Runtime},
        {"comp_volume", FieldGroup::Runtime},
        {"raw_volume", FieldGroup::Runtime},
        {"idle", FieldGroup::Runtime},
        {"status", FieldGroup::Runtime},
        {"status2", FieldGroup::Runtime},
        {"tox", FieldGroup::Runtime},
        {"toy", FieldGroup::Runtime},
        {"frx", FieldGroup::Runtime},
        {"fry", FieldGroup::Runtime},
        {"walking", FieldGroup::Runtime},
        {"goto_x", FieldGroup::Runtime},
        {"goto_y", FieldGroup::Runtime},
        {"attack_cn", FieldGroup::Runtime},
        {"skill_nr", FieldGroup::Runtime},
        {"skill_target1", FieldGroup::Runtime},
        {"skill_target2", FieldGroup::Runtime},
        {"use_nr", FieldGroup::Runtime},
        {"misc_action", FieldGroup::Runtime},
        {"misc_target1", FieldGroup::Runtime},
        {"misc_target2", FieldGroup::Runtime},
        {"cerrno", FieldGroup::Runtime},
        {"escape_timer", FieldGroup::Runtime},
        {"enemy", FieldGroup::Runtime},
        {"current_enemy", FieldGroup::Runtime},
        {"retry", FieldGroup::Runtime},
        {"stunned", FieldGroup::Runtime},
        {"last_action", FieldGroup::Runtime},
        {"lastattack", FieldGroup::Runtime},
        {"unreach", FieldGroup::Runtime},
        {"unreachx", FieldGroup::Runtime},
        {"unreachy", FieldGroup::Runtime},
        {"queued_spells", FieldGroup::Runtime},
        {"usurped_by", FieldGroup::Runtime},
        {"awake", FieldGroup::Runtime},
};

bool starts_with(const std::string &s, const char *prefix)
{
    return s.compare(0, strlen(prefix), prefix) == 0;
}

} // namespace

FieldGroup field_group(RecordKind kind, const std::string &key)
{
    if (kind == RecordKind::Item) {
        for (const Row &r : ITEM_ROWS) {
            if (key == r.key) {
                return r.group;
            }
        }
        return FieldGroup::Other;
    }
    for (const Row &r : CHARACTER_ROWS) {
        if (key == r.key) {
            return r.group;
        }
    }
    if (starts_with(key, "npc_say_")) {
        return FieldGroup::Speech;
    }
    if (starts_with(key, "npc_")) {
        return FieldGroup::Behaviour; /* what is not named above: fight mode, help, teaching, orders */
    }
    if (starts_with(key, "state_") || starts_with(key, "stunrun_") || starts_with(key, "malte_") ||
        starts_with(key, "cityattack_")) {
        return FieldGroup::State;
    }
    if (starts_with(key, "player_") || starts_with(key, "corpse_")) {
        return FieldGroup::Player;
    }
    return FieldGroup::Other;
}

const std::vector<FieldGroup> &group_order(RecordKind kind)
{
    static const std::vector<FieldGroup> item = {FieldGroup::Identity, FieldGroup::Look,    FieldGroup::WhatItDoes,
                                                 FieldGroup::Flags,    FieldGroup::Bonuses, FieldGroup::WearAndAge,
                                                 FieldGroup::Place,    FieldGroup::Other};
    static const std::vector<FieldGroup> character = {FieldGroup::Identity, FieldGroup::Look,      FieldGroup::Place,
                                                      FieldGroup::Stats,    FieldGroup::Inventory, FieldGroup::Flags,
                                                      FieldGroup::Speech,   FieldGroup::Behaviour, FieldGroup::State,
                                                      FieldGroup::Player,   FieldGroup::Runtime,   FieldGroup::Other};

    return kind == RecordKind::Item ? item : character;
}

const char *group_title(FieldGroup g)
{
    switch (g) {
    case FieldGroup::Identity:
        return "Identity";
    case FieldGroup::Look:
        return "Look";
    case FieldGroup::WhatItDoes:
        return "What it does";
    case FieldGroup::Place:
        return "Place";
    case FieldGroup::Stats:
        return "Stats";
    case FieldGroup::Bonuses:
        return "Bonuses";
    case FieldGroup::Inventory:
        return "Inventory";
    case FieldGroup::Flags:
        return "Flags";
    case FieldGroup::WearAndAge:
        return "Wear and age";
    case FieldGroup::Speech:
        return "Speech";
    case FieldGroup::Behaviour:
        return "Behaviour";
    case FieldGroup::State:
        return "State it remembers";
    case FieldGroup::Player:
        return "Player and body data";
    case FieldGroup::Runtime:
        return "Kept while the game runs";
    case FieldGroup::Other:
        break;
    }
    return "Other";
}
