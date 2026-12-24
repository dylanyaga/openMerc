/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "world/npc_kinds.h"

#include <algorithm>
#include "Common/npc_numbers.h"
#include "Common/placed_npc.h"
#include "world/area_names.h"
#include "world/record_file.h"
#include "world/spawners.h"

std::map<int, int> placed_counts(const MapData &map)
{
    std::map<int, int> out;

    for (const Npc &n : map.npcs) {
        if (!n.deleted && n.kind()) {
            out[n.kind()]++;
        }
    }
    return out;
}

std::string kind_areas(const MapData &map, int number)
{
    std::map<std::string, int> counts;
    std::string out;

    for (int i : map.placed_npcs_of(number)) {
        const Npc &n = map.npcs[(size_t)i];

        if (const int a = area_index_at(map.areas, n.x, n.y); a >= 0) {
            counts[map.areas[(size_t)a].name]++;
        }
    }
    std::vector<std::pair<std::string, int>> rows(counts.begin(), counts.end());

    std::stable_sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const auto &[name, count] : rows) {
        out += (out.empty() ? "" : "; ") + std::to_string(count) + " in " + name;
    }
    return out;
}

std::vector<std::string> character_users(const MapData &map, int number)
{
    std::vector<std::string> out;

    for (const KnownNpc &k : KNOWN_NPCS) {
        if (k.number == number) {
            out.push_back(std::string("the game: without it, ") + k.without);
        }
    }
    for (size_t part = 0; part < map.tables.labyrinth.size(); part++) {
        if (map.tables.labyrinth[part].keeper == number) {
            out.push_back("the game: without it, part " + std::to_string(part + 1) +
                          " of the Labyrinth cannot be finished");
        }
    }
    const std::map<int, int> placed = placed_counts(map);

    for (const Npc &n : map.npcs) { /* a kind's NPCs speak for it */
        if (!n.deleted && !placed.contains(n.number) && table_int(n.table, "npc_protect_template") == number) {
            out.push_back("NPC " + std::to_string(n.number) + " (" + n.name + "), who protects it");
        }
    }
    for (const PlacedItem &it : map.items) {
        if (it.deleted || !spawner_kind((int)table_int(it.table, "driver"))) {
            continue;
        }
        const std::vector<int> made = spawned_templates(it.table);

        if (std::find(made.begin(), made.end(), number) != made.end()) {
            out.push_back("item " + std::to_string(it.number) + " (" + it.name + "), which calls it up");
        }
    }
    for (const auto &[id, q] : map.quests) {
        const auto names = [number](const std::vector<int> &list) {
            return std::find(list.begin(), list.end(), number) != list.end();
        };

        if (q.giver == number || q.ender == number ||
            std::any_of(q.objectives.begin(), q.objectives.end(),
                        [&](const QuestObjective &o) { return names(o.kinds) || names(o.npcs); })) {
            out.push_back("quest " + std::to_string(id) + " (" + q.title + ")");
        }
    }
    for (const KnowledgeTopic &topic : map.knowledge.topics) {
        if (std::any_of(topic.answers.begin(), topic.answers.end(),
                        [number](const KnowledgeAnswer &a) { return a.npc == number; })) {
            out.push_back("topic " + std::to_string(topic.number) + " (" + topic.name + ") under Talk");
        }
    }
    return out;
}

std::string missed_note(const MapData &map, const std::set<int> &off)
{
    std::string out;

    for (int i : off) {
        const Npc &n = map.npcs[(size_t)i];

        if (!n.on_map()) {
            continue;
        }
        for (const std::string &user : character_users(map, n.number)) {
            out += (out.empty() ? "" : "; ") + n.name + " is missed by " + user;
        }
    }
    return out.empty() ? out : out + " (Ctrl+Z brings it back)";
}

bool npc_own_or_place(const std::string &key)
{
    return key != "temp" && (npc_place_field(key) || npc_own_bit(key));
}

bool npc_field_hidden(const std::string &key)
{
    return key == "temp" || key == "dir" || key == "used";
}
