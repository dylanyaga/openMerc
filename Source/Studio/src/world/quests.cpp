/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/quests.h"

#include <algorithm>
#include <cstdlib>
#include "Common/flags.h"
#include "Common/itemdrivers.h"
#include "world/record_file.h"
#include "world/template_names.h"

namespace fs = std::filesystem;

namespace {

const ItemTemplate *template_of(const MapData &map, int number)
{
    const auto it = std::find_if(map.item_templates.begin(), map.item_templates.end(),
                                 [number](const ItemTemplate &t) { return t.number == number && !t.deleted; });

    return it == map.item_templates.end() ? nullptr : &*it;
}

bool is_item(const MapData &map, int number, bool of_quests)
{
    const ItemTemplate *t = template_of(map, number);

    return t && (table_int(t->table, "driver") == IDR_QUESTITEM) == of_quests;
}

/* the server's reason names the file's key: here it is called as the form calls it */
std::string in_form_words(const std::string &why)
{
    static constexpr std::pair<const char *, const char *> KEYS[] = {{"title", "Title"},
                                                                     {"giver", "Given by"},
                                                                     {"ender", "Ends with"},
                                                                     {"offer", "Offering it"},
                                                                     {"underway", "While it is under way"},
                                                                     {"done", "When all is done"},
                                                                     {"objectives", "What the player has to do"},
                                                                     {"rewards", "What the player gets"},
                                                                     {"choice", "And one of these"}};

    for (const auto &[key, words] : KEYS) {
        if (why.starts_with(std::string(key) + ": ")) {
            return words + why.substr(std::string(key).size());
        }
    }
    return why;
}

} // namespace

QuestWorld quest_world(const MapData &map)
{
    const auto npc = [&map](int number) {
        const int i = map.npc_index(number);

        return i >= 0 && !map.npcs[(size_t)i].deleted ? &map.npcs[(size_t)i] : nullptr;
    };

    return {.npc =
                    [npc](int n) {
                        const Npc *who = npc(n);
                        return who && who->kind();
                    },
            .kind =
                    [npc](int n) {
                        const Npc *who = npc(n);
                        return who && !who->kind();
                    },
            .item = [&map](int n) { return is_item(map, n, false); },
            .quest_item = [&map](int n) { return is_item(map, n, true); },
            .placed_item =
                    [&map](int n) {
                        return std::any_of(map.items.begin(), map.items.end(), [n](const PlacedItem &it) {
                            return it.number == n && !it.deleted && (table_int(it.table, "flags") & IF_USE);
                        });
                    },
            .area =
                    [&map](const std::string &name) {
                        return std::any_of(map.areas.begin(), map.areas.end(),
                                           [&name](const Area &a) { return a.name == name; });
                    },
            .character_name =
                    [npc](int n) {
                        const Npc *who = npc(n);
                        return who ? who->name : std::string();
                    },
            .item_name =
                    [names = TemplateNames(map).names](int n) {
                        const auto t = names.find(n);
                        return t == names.end() ? std::string() : t->second;
                    }};
}

bool load_quests(const fs::path &dir, std::map<int, Quest> &quests, std::string &err)
{
    const QuestWorld lenient = any_quest_world();
    std::error_code ec;

    quests.clear();
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        if (e.path().extension() != ".toml") {
            continue;
        }
        const int number = atoi(e.path().stem().string().c_str());
        RecordFile file;
        Quest q;
        std::string why;

        if (!read_record(e.path().string(), file, err)) {
            return false;
        }
        if (!quest_from_toml(file.table, number, lenient, q, why)) {
            err = e.path().string() + ": " + why;
            return false;
        }
        if (!quests.emplace(number, q).second) {
            err = e.path().string() + ": there is another quest " + std::to_string(number);
            return false;
        }
    }
    return true;
}

std::string quest_problem(const Quest &q, const QuestWorld &world)
{
    const std::pair<const char *, bool> parts[] = {{"a title", !q.title.empty()},
                                                   {"an NPC who gives it", q.giver != 0},
                                                   {"the text that offers it", !q.offer.empty()},
                                                   {"the text when all is done", !q.done.empty()},
                                                   {"something to do", !q.objectives.empty()}};
    std::string why;

    for (const auto &[part, there] : parts) {
        why += there ? "" : (why.empty() ? "it still needs " : ", ") + std::string(part);
    }
    if (!why.empty()) {
        return why;
    }
    TomlTable t;
    Quest again;

    if (!toml_parse(quest_toml(q, world), t, why) || !quest_from_toml(t, q.number, world, again, why)) {
        return in_form_words(why);
    }
    return "";
}

QuestProblems quest_problems(const std::map<int, Quest> &quests, const QuestWorld &world)
{
    QuestProblems out;
    std::vector<Quest> all;

    for (const auto &[number, q] : quests) {
        if (const std::string why = quest_problem(q, world); !why.empty()) {
            out.of[number] = why;
        }
        all.push_back(q);
    }
    check_quest_links(all, out.together);
    return out;
}

void turn_into(QuestObjective &o, QuestGoal goal)
{
    const auto takes = [goal](const char *key) {
        return quest_goal_takes(goal, key);
    };
    QuestObjective now;

    now.goal = goal;
    now.text = o.text;
    now.count = goal == QuestGoal::talk || goal == QuestGoal::explore ? 1 : o.count;
    if (takes("kind")) {
        now.kinds = o.kinds;
    }
    if (takes("npc")) {
        now.npcs = o.npcs;
    }
    if (takes("class")) {
        now.monster_class = o.monster_class;
    }
    if (takes("group")) {
        now.group = o.group;
    }
    if (takes("area")) {
        now.area = o.area;
    }
    o = now;
}

int free_quest_number(const std::map<int, Quest> &quests)
{
    int n = 1;

    while (quests.contains(n)) {
        n++;
    }
    return n;
}
