/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/map_check.h"
#include "world/words.h"
#include "world/knowledge.h"
#include "world/quests.h"
#include <map>
#include <set>
#include "world/item_family.h"

namespace {

/* whether the number is a character's: the one its set of pictures begins with */
bool is_character(const NumberedSprites &sprites, int number)
{
    const auto at = sprites.names().find(number);

    return at != sprites.names().end() && at->second.starts_with("characters/");
}

} // namespace

std::vector<MapIssue> check_map(const MapData &map, const SpriteFiles *files, size_t limit)
{
    std::vector<MapIssue> out;
    auto add = [&](const std::string &text, int x, int y) {
        if (out.size() < limit) {
            out.push_back({text, x, y});
        }
    };
    struct Count {
        int tiles = 0;
        int x = -1, y = -1; /* the first tile */
    };
    std::map<int, Count> no_floor, no_object, no_decor, no_zone;

    for (int y = 0; y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            const Tile &t = map.at(x, y);
            auto note = [&](std::map<int, Count> &where, int key) {
                Count &c = where[key];

                if (!c.tiles++) {
                    c.x = x;
                    c.y = y;
                }
            };

            if (files && t.sprite && !files->has_file(t.sprite)) {
                note(no_floor, t.sprite);
            }
            if (files && t.fsprite && !files->has_file(t.fsprite)) {
                note(no_object, t.fsprite);
            }
            if (files && t.decor && !files->has_file(t.decor)) {
                note(no_decor, t.decor);
            }
            if (t.zone && !map.zones.count(t.zone)) {
                note(no_zone, t.zone);
            }
        }
    }
    for (const auto &kv : no_floor) {
        add("Background sprite " + std::to_string(kv.first) + " has no picture (" +
                    counted((size_t)kv.second.tiles, "tile") + ")",
            kv.second.x, kv.second.y);
    }
    for (const auto &kv : no_object) {
        add("Foreground sprite " + std::to_string(kv.first) + " has no picture (" +
                    counted((size_t)kv.second.tiles, "tile") + ")",
            kv.second.x, kv.second.y);
    }
    for (const auto &kv : no_decor) {
        add("Decoration sprite " + std::to_string(kv.first) + " has no picture (" +
                    counted((size_t)kv.second.tiles, "tile") + ")",
            kv.second.x, kv.second.y);
    }
    for (const auto &kv : no_zone) {
        add("Zone " + std::to_string(kv.first) + " is painted on " + counted((size_t)kv.second.tiles, "tile") +
                    " but does not exist",
            kv.second.x, kv.second.y);
    }
    /* a pentagram's number says how much solving the quest is worth: two with one number are a mistake */
    std::map<int, Count> numbers;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && p.family == ItemFamily::Pentagram) {
            Count &c = numbers[(int)item_slot(p.table, IDD_PENTA_NUMBER)];

            if (!c.tiles++) {
                c.x = p.x;
                c.y = p.y;
            }
        }
    }
    for (const auto &kv : numbers) {
        if (kv.second.tiles > 1) {
            add("Pentagram number " + std::to_string(kv.first) + " is used by " + std::to_string(kv.second.tiles) +
                        " pentagrams",
                kv.second.x, kv.second.y);
        }
    }
    std::set<int> missing_item_sprite;

    for (const PlacedItem &it : map.items) {
        if (!it.deleted && files && it.sprite && !files->has_file(it.sprite) &&
            missing_item_sprite.insert(it.sprite).second) {
            add("Item " + std::to_string(it.number) + " (" + it.name + ") uses sprite " + std::to_string(it.sprite) +
                        ", which has no picture",
                it.x, it.y);
        }
    }
    std::set<int> wrong_look; /* told once for each sprite, a kind that is not on the map too */

    for (const Npc &n : map.npcs) {
        if (n.deleted || !files || !n.sprite || is_character(files->sprites(), n.sprite) ||
            !wrong_look.insert(n.sprite).second) {
            continue;
        }
        const std::string who = "NPC " + std::to_string(n.number) + " (" + n.name + ")";

        if (files->has_file(n.sprite)) {
            add(who + " looks like " + files->sprites().file(n.sprite) + ", which is not a character", n.x, n.y);
        } else {
            add(who + " uses sprite " + std::to_string(n.sprite) + ", which has no picture", n.x, n.y);
        }
    }
    std::map<int, int> standing; /* tile -> the first NPC there */

    for (const Npc &n : map.npcs) {
        if (n.deleted || !n.on_map()) {
            continue;
        }
        const std::string who = "NPC " + std::to_string(n.number) + " (" + n.name + ")";

        if (MapData::inside(n.x, n.y) && (map.at(n.x, n.y).flags & 1u)) { /* MOVEBLOCK */
            add(who + " stands on a tile nobody can walk on", n.x, n.y);
        }
        const auto here = standing.emplace(n.x + n.y * MAP_SIZE, n.number);

        if (!here.second) {
            add(who + " shares its tile with NPC " + std::to_string(here.first->second), n.x, n.y);
        }
    }
    const QuestProblems quests = quest_problems(map.quests, quest_world(map));

    for (const auto &[number, why] : quests.of) {
        add("Quest " + std::to_string(number) + " (" + map.quests.at(number).title + "): " + why, -1, -1);
    }
    if (!quests.together.empty()) {
        add("Quests: " + quests.together, -1, -1);
    }
    for (const auto &[file, why] : knowledge_problems(map.knowledge, knowledge_names(map))) {
        add("Knowledge " + file + ": " + why, -1, -1);
    }
    std::map<std::string, int> names;

    for (size_t i = 0; i < map.areas.size(); i++) {
        const Area &a = map.areas[i];
        const auto first = names.emplace(a.name, (int)i);

        if (!first.second) {
            add("Two areas are called \"" + a.name + "\"", a.x1, a.y1);
        }
    }
    return out;
}
