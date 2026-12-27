/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/npc_draft.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <set>
#include <span>
#include <tuple>
#include "Common/creature_experience.h"
#include "Common/flags.h"
#include "Common/sizes.h"
#include "Common/placed_npc.h"
#include "world/looks.h"
#include "world/record_file.h"

namespace {

constexpr int MAX_STAT = 250, MAX_POOL = 9999, MAX_BONUS = 255;

bool any_number(const TomlTable &t, const std::string &key)
{
    const TomlValue *v = table_find(t, key);

    return v && std::any_of(v->array.begin(), v->array.end(), [](const TomlValue &e) { return e.integer != 0; });
}

bool merchant(const Npc &n)
{
    return (n.flags() & CF_MERCHANT) || any_number(n.table, "npc_sale");
}

bool monster(const Npc &n)
{
    return (table_int(n.table, "kindred") & KIN_MONSTER) && !merchant(n);
}

bool guard(const Npc &n)
{
    return !merchant(n) &&
           (!table_string(n.table, "npc_say_guard_shout").empty() || any_number(n.table, "npc_patrol_stops"));
}

bool townsperson(const Npc &n)
{
    return !(table_int(n.table, "kindred") & KIN_MONSTER) && !merchant(n) && !guard(n) &&
           (table_int(n.table, "npc_talkative") || !table_string(n.table, "npc_say_greeting").empty());
}

const std::vector<NpcRole> ROLES = {
        {"Monster",
         "Attacks players; may wander about",
         monster,
         {{"alignment", "Alignment (below 0 is evil)"},
          {"npc_random_walk", "Wanders every (ticks, 0 = stays)"},
          {"npc_random_walk_distance", "How far it wanders"},
          {"npc_attack_groups", "Attacks these groups"},
          {"npc_help_group", "Helps the others of this group"},
          {"npc_say_enemy", "Says on seeing an enemy"},
          {"npc_say_kill", "Says on a kill"},
          {"npc_say_death", "Says on dying"},
          {"gold", "Gold it carries"}}},
        {"Guard",
         "Keeps order and shouts for help",
         guard,
         {{"alignment", "Alignment"},
          {"npc_help_group", "Helps the others of this group"},
          {"npc_attack_groups", "Attacks these groups"},
          {"npc_say_guard_shout", "Shouts for help with"},
          {"npc_say_enemy", "Says on seeing an enemy"}}},
        {"Merchant",
         "Buys and sells",
         merchant,
         {{"item", "Sells"},
          {"npc_sale", "Also interested in"},
          {"gold", "Gold it has"},
          {"npc_say_greeting", "Greets with"}}},
        {"Townsperson",
         "Lives in the town and talks",
         townsperson,
         {{"npc_talkative", "How talkative"}, {"npc_say_greeting", "Greets with"}}},
};

/* what only one character in its place holds, and what it has lived through */
bool belongs_to_the_one(const std::string &key)
{
    static const std::set<std::string> keys = {"x",
                                               "y",
                                               "tox",
                                               "toy",
                                               "frx",
                                               "fry",
                                               "npc_rest_pos",
                                               "npc_rest_dir",
                                               "npc_patrol_stops",
                                               "npc_doors_to_close",
                                               "npc_lights_to_keep",
                                               "npc_die_at"};

    for (const char *prefix : {"state_", "stunrun_", "malte_", "cityattack_"}) {
        if (key.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return keys.count(key);
}

/* the value `v` times `factor`, at least 1 and at most `top`; 0 stays 0 */
int64_t scaled(int64_t v, double factor, int top)
{
    return v > 0 ? std::clamp<int64_t>(std::llround((double)v * factor), 1, top) : v;
}

/* what the server would say it is worth, from its table */
double experience(const TomlTable &t)
{
    CreatureValues c;
    const auto rows = [&t](const char *key, std::span<int> out) {
        if (const TomlValue *v = table_find(t, key)) {
            for (size_t i = 0; i < out.size() && i < v->array.size(); i++) {
                out[i] = v->array[i].array.empty() ? 0 : (int)v->array[i].array[ST_BARE].integer;
            }
        }
    };
    const auto pool = [&t](const char *key) {
        const TomlValue *v = table_find(t, key);

        return v && !v->array.empty() ? (int)v->array[ST_BARE].integer : 0;
    };

    rows("attrib", c.attrib);
    rows("skill", c.skill);
    c.hp = pool("hp");
    c.end = pool("endurance");
    c.mana = pool("mana");
    return (double)creature_experience(c);
}

} // namespace

const std::vector<NpcRole> &npc_roles()
{
    return ROLES;
}

std::vector<std::vector<int>> npc_role_bases(const MapData &map)
{
    std::vector<std::vector<int>> out(ROLES.size());
    std::vector<std::set<std::tuple<std::string, int, int>>> seen(ROLES.size());
    std::vector<int> order;

    for (size_t i = 0; i < map.npcs.size(); i++) {
        if (!map.npcs[i].deleted && !map.npcs[i].kind() && map.npcs[i].sprite > 0) {
            order.push_back((int)i);
        }
    }
    std::sort(order.begin(), order.end(),
              [&map](int a, int b) { return map.npcs[(size_t)a].number < map.npcs[(size_t)b].number; });
    for (int i : order) {
        const Npc &n = map.npcs[(size_t)i];

        for (size_t r = 0; r < ROLES.size(); r++) {
            if (ROLES[r].matches(n) && seen[r].insert({n.name, n.sprite, npc_level(n.table)}).second) {
                out[r].push_back(i);
            }
        }
    }
    return out;
}

TomlTable npc_draft(const MapData &map, int base)
{
    TomlTable out = map.npcs[(size_t)base].table;

    std::erase_if(out, [](const auto &kv) { return belongs_to_the_one(kv.first); });
    table_set(out, "flags", int_value((int64_t)((uint64_t)table_int(out, "flags") & ~CF_RESPAWN)));
    return out;
}

int npc_kind_for_draft(const MapData &map, const TomlTable &fields)
{
    int best = -1, fewest = 0;

    for (size_t i = 0; i < map.npcs.size(); i++) {
        const Npc &k = map.npcs[i];

        if (k.deleted || k.kind() || !npc_kinds_difference(fields, npc_draft(map, (int)i)).empty()) {
            continue;
        }
        if (const int own = std::popcount(npc_own_differences(fields, k.table)); best < 0 || own < fewest) {
            best = (int)i;
            fewest = own;
        }
    }
    return best;
}

void set_npc_text(TomlTable &fields, const std::string &name, const std::string &description)
{
    const bool the = table_string(fields, "reference").rfind("the ", 0) == 0;

    table_set(fields, "name", string_value(name));
    table_set(fields, "reference", string_value(the ? "the " + name : name));
    table_set(fields, "description", string_value(description));
}

int npc_level(const TomlTable &fields)
{
    int64_t sum = 0, count = 0;

    if (const TomlValue *v = table_find(fields, "attrib")) {
        for (const TomlValue &row : v->array) {
            if (!row.array.empty()) {
                sum += row.array[ST_BARE].integer;
                count++;
            }
        }
    }
    return count ? (int)std::max<int64_t>(1, (sum + count / 2) / count) : 1;
}

TomlTable scale_npc(const TomlTable &fields, int level)
{
    TomlTable out = fields;
    const int own = npc_level(fields);

    if (level == own) {
        return out;
    }
    const double factor = (double)level / (double)own;
    const auto raise = [factor](std::vector<TomlValue> &row, int top) {
        row[ST_BARE].integer = scaled(row[ST_BARE].integer, factor, top);
        /* a maximum below the value would read as more than full */
        if (row.size() > ST_MAX && row[ST_MAX].integer > 0) {
            row[ST_MAX].integer = std::max(row[ST_MAX].integer, row[ST_BARE].integer);
        }
    };

    for (auto &[key, v] : out) {
        if (key == "attrib" || key == "skill") {
            for (TomlValue &row : v.array) {
                if (!row.array.empty()) {
                    raise(row.array, MAX_STAT);
                }
            }
        } else if (key == "hp" || key == "endurance" || key == "mana") {
            if (!v.array.empty()) {
                raise(v.array, MAX_POOL);
            }
        } else if (key == "weapon_bonus" || key == "armor_bonus") {
            v.integer = scaled(v.integer, factor, MAX_BONUS);
        }
    }
    const double before = experience(fields), points = (double)table_int(fields, "points_tot");

    if (before > 0 && points > 0) {
        const double now = std::min(points * experience(out) / before, 2e9);

        table_set(out, "points_tot", int_value(std::llround(now)));
    }
    return out;
}

std::vector<std::string> npc_problems(const NpcRole &role, const TomlTable &fields, const ArtLibrary &art)
{
    std::vector<std::string> out;
    const int64_t alignment = table_int(fields, "alignment");

    if (table_string(fields, "name").empty()) {
        out.push_back("Enter a name.");
    }
    if (!is_look(art, (int)table_int(fields, "sprite"))) {
        out.push_back("Choose a character's picture.");
    }
    if (alignment < -10000 || alignment > 10000) {
        out.push_back("The alignment must be from -10000 to 10000.");
    }
    if (std::string(role.name) == "Merchant" && !any_number(fields, "item") && !any_number(fields, "npc_sale")) {
        out.push_back("Give the merchant something to sell.");
    }
    return out;
}
