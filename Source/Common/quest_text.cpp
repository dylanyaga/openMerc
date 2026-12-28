/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/monster_classes.h"
#include "Common/quest_text.h"

#include <algorithm>
#include <map>

#include "Common/content_text.h"
#include "Common/ranks.h"
#include "Common/sizes.h"
#include "Common/skill_table.h"

namespace {

/* ---- the objectives ---- */

/* What an objective row may say after its text and count: a word and its value */
struct ObjectiveKey {
    const char *word;
    const char *called; /* what there is none of when the value is wrong */
    /* the value into the objective; false: not a value for it */
    bool (*read)(const TomlValue &v, const QuestWorld &world, QuestObjective &o);
    /* its words and values as they are written, "" for none; each name it stands for is added to names */
    std::string (*write)(const QuestObjective &o, const QuestWorld &world, std::string &names);
};

void add_name(std::string &names, const std::string &name)
{
    if (!name.empty()) {
        names += (names.empty() ? "" : ", ") + name;
    }
}

std::string write_numbers(const char *word, const std::vector<int> &list, const QuestWorld &world, std::string &names)
{
    std::string s;

    for (int n : list) {
        s += std::string(", \"") + word + "\", " + std::to_string(n);
        add_name(names, world.character_name ? world.character_name(n) : "");
    }
    return s;
}

std::string write_number(const char *word, int n)
{
    return n ? std::string(", \"") + word + "\", " + std::to_string(n) : "";
}

constexpr ObjectiveKey KEY_ITEM = {"item", "item",
                                   [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                       o.item = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
                                       return o.item && world.item(o.item);
                                   },
                                   [](const QuestObjective &o, const QuestWorld &world, std::string &names) {
                                       add_name(names, o.item && world.item_name ? world.item_name(o.item) : "");
                                       return write_number("item", o.item);
                                   }};
constexpr ObjectiveKey KEY_QUEST_ITEM = {"item", "quest item",
                                         [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                             o.item = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
                                             return o.item && world.quest_item(o.item);
                                         },
                                         KEY_ITEM.write};
constexpr ObjectiveKey KEY_INSTEAD_OF = {
        "instead_of", "item",
        [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
            o.instead_of = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
            return o.instead_of && world.item(o.instead_of);
        },
        [](const QuestObjective &o, const QuestWorld &world, std::string &names) {
            add_name(names, o.instead_of && world.item_name ? world.item_name(o.instead_of) : "");
            return write_number("instead_of", o.instead_of);
        }};
constexpr ObjectiveKey KEY_KIND = {"kind", "kind",
                                   [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                       o.kinds.push_back(toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0);
                                       return o.kinds.back() && world.kind(o.kinds.back());
                                   },
                                   [](const QuestObjective &o, const QuestWorld &world, std::string &names) {
                                       return write_numbers("kind", o.kinds, world, names);
                                   }};
constexpr ObjectiveKey KEY_NPC = {"npc", "npc",
                                  [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                      o.npcs.push_back(toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0);
                                      return o.npcs.back() && world.npc(o.npcs.back());
                                  },
                                  [](const QuestObjective &o, const QuestWorld &world, std::string &names) {
                                      return write_numbers("npc", o.npcs, world, names);
                                  }};
constexpr ObjectiveKey KEY_CLASS = {"class", "class",
                                    [](const TomlValue &v, const QuestWorld &, QuestObjective &o) {
                                        o.monster_class = toml_is_number(v, 1, 127) ? (int)v.integer : 0;
                                        return o.monster_class != 0;
                                    },
                                    [](const QuestObjective &o, const QuestWorld &, std::string &names) {
                                        if (const char *name = monster_class_name(o.monster_class)) {
                                            add_name(names, name);
                                        }
                                        return write_number("class", o.monster_class);
                                    }};
constexpr ObjectiveKey KEY_GROUP = {
        "group", "group",
        [](const TomlValue &v, const QuestWorld &, QuestObjective &o) {
            o.group = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
            return o.group != 0;
        },
        [](const QuestObjective &o, const QuestWorld &, std::string &) { return write_number("group", o.group); }};
constexpr ObjectiveKey KEY_AREA = {"area", "area",
                                   [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                       o.area = toml_is_text(v) ? v.string : "";
                                       return !o.area.empty() && world.area(o.area);
                                   },
                                   [](const QuestObjective &o, const QuestWorld &, std::string &) {
                                       return o.area.empty() ? std::string() : ", \"area\", " + toml_quote(o.area);
                                   }};

bool read_thing(const TomlValue &v, const QuestWorld &world, QuestObjective &o)
{
    o.things.push_back(toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0);
    return o.things.back() && world.placed_item(o.things.back());
}

std::string write_things(const char *word, const QuestObjective &o)
{
    std::string s;

    for (int n : o.things) {
        s += write_number(word, n);
    }
    return s;
}

constexpr ObjectiveKey KEY_CHEST = {
        "chest", "placed item to use", read_thing,
        [](const QuestObjective &o, const QuestWorld &, std::string &) { return write_things("chest", o); }};
constexpr ObjectiveKey KEY_THING = {
        "thing", "placed item to use", read_thing,
        [](const QuestObjective &o, const QuestWorld &, std::string &) { return write_things("thing", o); }};
constexpr ObjectiveKey KEY_WITH = {"with", "item",
                                   [](const TomlValue &v, const QuestWorld &world, QuestObjective &o) {
                                       o.item = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
                                       return o.item && (world.item(o.item) || world.quest_item(o.item));
                                   },
                                   [](const QuestObjective &o, const QuestWorld &world, std::string &names) {
                                       add_name(names, o.item && world.item_name ? world.item_name(o.item) : "");
                                       return write_number("with", o.item);
                                   }};
constexpr ObjectiveKey KEY_CHANCE = {"chance", "chance (1 to 100 percent)",
                                     [](const TomlValue &v, const QuestWorld &, QuestObjective &o) {
                                         o.chance = toml_is_number(v, 1, 100) ? (int)v.integer : 0;
                                         return o.chance != 0;
                                     },
                                     [](const QuestObjective &o, const QuestWorld &, std::string &) {
                                         return o.chance == 100 ? std::string() : write_number("chance", o.chance);
                                     }};

bool names_someone(const QuestObjective &o)
{
    return !o.kinds.empty() || !o.npcs.empty() || o.monster_class || o.group;
}

struct GoalRules {
    QuestGoal goal;
    const char *name;
    std::vector<const ObjectiveKey *> keys; /* what its rows may say, in the order they are written */
    bool (*complete)(const QuestObjective &o);
    const char *needs; /* said when it is not */
};

const GoalRules goals[] = {
        {QuestGoal::kill,
         "kill",
         {&KEY_KIND, &KEY_NPC, &KEY_CLASS, &KEY_GROUP, &KEY_AREA},
         names_someone,
         "\"kind\", \"npc\", \"class\" or \"group\""},
        {QuestGoal::bring, "bring", {&KEY_ITEM}, [](const QuestObjective &o) { return o.item != 0; }, "\"item\""},
        {QuestGoal::collect,
         "collect",
         {&KEY_QUEST_ITEM, &KEY_INSTEAD_OF, &KEY_KIND, &KEY_NPC, &KEY_CLASS, &KEY_GROUP, &KEY_AREA, &KEY_CHEST,
          &KEY_CHANCE},
         [](const QuestObjective &o) { return o.item && (names_someone(o) || (!o.things.empty() && !o.instead_of)); },
         "\"item\", and who (\"kind\", \"npc\", \"class\", \"group\") or what (\"chest\") has it; "
         "\"instead_of\" needs who"},
        {QuestGoal::deliver,
         "deliver",
         {&KEY_QUEST_ITEM},
         [](const QuestObjective &o) { return o.item != 0; },
         "\"item\""},
        {QuestGoal::talk,
         "talk",
         {&KEY_KIND, &KEY_NPC},
         [](const QuestObjective &o) { return names_someone(o) && o.count == 1; },
         "\"npc\" or \"kind\", and happens once"},
        {QuestGoal::explore,
         "explore",
         {&KEY_AREA},
         [](const QuestObjective &o) { return !o.area.empty() && o.count == 1; },
         "\"area\", and happens once"},
        {QuestGoal::use,
         "use",
         {&KEY_THING, &KEY_WITH},
         [](const QuestObjective &o) {
             return (size_t)o.count <= o.things.size() && o.things.size() <= QUEST_THINGS_MAX;
         },
         "as many different \"thing\" as are to be used"},
        {QuestGoal::points, "points", {}, [](const QuestObjective &) { return true; }, ""},
};

const GoalRules &rules_of(QuestGoal goal)
{
    return *std::find_if(std::begin(goals), std::end(goals), [goal](const GoalRules &g) { return g.goal == goal; });
}

std::string objective_row(const QuestObjective &o, const QuestWorld &world)
{
    const GoalRules &g = rules_of(o.goal);
    std::string row = std::string("  [\"") + g.name + "\", " + toml_quote(o.text) + ", " + std::to_string(o.count),
                names;

    for (const ObjectiveKey *k : g.keys) {
        row += k->write(o, world, names);
    }
    return row + "]," + (names.empty() ? "" : " # " + names) + "\n";
}

bool read_objective(const TomlValue &row, const QuestWorld &world, QuestObjective &o, std::string &err)
{
    const std::vector<TomlValue> &a = row.array;

    if (row.type != TomlValue::Type::array || a.size() < 3 || a.size() % 2 == 0 || !toml_is_text(a[0]) ||
        !toml_is_text(a[1])) {
        err = "every row is [\"what\", \"its line in the log\", how many, \"word\", value, ...]";
        return false;
    }
    const auto g = std::find_if(std::begin(goals), std::end(goals),
                                [&a](const GoalRules &rules) { return a[0].string == rules.name; });

    if (g == std::end(goals)) {
        err = "there is no objective \"" + a[0].string + "\"";
        return false;
    }
    o.goal = g->goal;
    o.text = a[1].string;
    if (o.text.empty() || o.text.size() > QUEST_TITLE_MAX) {
        err = "a line of 1 to " + std::to_string(QUEST_TITLE_MAX) + " bytes is needed";
        return false;
    }
    if (!toml_is_number(a[2], 1, 10000)) {
        err = "\"" + o.text + "\": how many is 1 to 10000";
        return false;
    }
    o.count = (int)a[2].integer;
    for (size_t i = 3; i < a.size(); i += 2) {
        const auto k = std::find_if(g->keys.begin(), g->keys.end(), [&a, i](const ObjectiveKey *key) {
            return toml_is_text(a[i]) && a[i].string == key->word;
        });

        if (k == g->keys.end()) {
            err = "\"" + o.text + "\": \"" + a[i].string + "\" says nothing about " + g->name;
            return false;
        }
        if (!(*k)->read(a[i + 1], world, o)) {
            err = "\"" + o.text + "\": no such " + (*k)->called;
            return false;
        }
    }
    if (!g->complete(o)) {
        err = "\"" + o.text + "\": needs " + g->needs;
        return false;
    }
    return true;
}

/* ---- the rewards ---- */

struct GiftRules {
    QuestGift gift;
    const char *name;
    bool names_something; /* a number says what, before the amount */
    int amount_unsaid;    /* the amount when a row leaves it out; -1 = it must say it */
    bool (*right)(const QuestReward &r, const QuestWorld &world);
    std::string (*called)(const QuestReward &r, const QuestWorld &world); /* for the comment */
};

bool is_skill(int n)
{
    return n >= 0 && n < MAXSKILL && skill_table[n].name[0];
}

std::string no_name(const QuestReward &, const QuestWorld &)
{
    return "";
}

bool is_some(const QuestReward &r, const QuestWorld &)
{
    return r.amount > 0;
}

const GiftRules gifts[] = {
        {QuestGift::exp, "exp", false, -1, is_some, no_name},
        {QuestGift::gold, "gold", false, -1, is_some, no_name},
        {QuestGift::item, "item", true, 1,
         [](const QuestReward &r, const QuestWorld &world) {
             return r.what > 0 && world.item(r.what) && r.amount > 0 && r.amount <= 40;
         },
         [](const QuestReward &r, const QuestWorld &world) {
             return world.item_name ? world.item_name(r.what) : std::string();
         }},
        {QuestGift::skill, "skill", true, 0,
         [](const QuestReward &r, const QuestWorld &) {
             return is_skill(r.what) && is_skill(r.amount) && r.amount != r.what;
         },
         [](const QuestReward &r, const QuestWorld &) {
             return skill_table[r.what].name + (r.amount ? std::string(", or ") + skill_table[r.amount].name : "");
         }},
        {QuestGift::points, "points", false, -1, is_some, no_name},
        {QuestGift::lesson, "lesson", false, -1, is_some, no_name},
};

std::string reward_row(const QuestReward &r, const QuestWorld &world)
{
    const GiftRules &g =
            *std::find_if(std::begin(gifts), std::end(gifts), [&r](const GiftRules &x) { return x.gift == r.gift; });
    const std::string name = g.called(r, world);

    return std::string("  [\"") + g.name + "\"" + (g.names_something ? ", " + std::to_string(r.what) : "") +
           (r.amount == g.amount_unsaid ? "" : ", " + std::to_string(r.amount)) + "]," +
           (name.empty() ? "" : " # " + name) + "\n";
}

bool read_reward(const TomlValue &row, const QuestWorld &world, QuestReward &r, std::string &err)
{
    const std::vector<TomlValue> &a = row.array;

    if (row.type != TomlValue::Type::array || a.empty() || !toml_is_text(a[0])) {
        err = "every row is [\"what\", number, ...]";
        return false;
    }
    const auto g = std::find_if(std::begin(gifts), std::end(gifts),
                                [&a](const GiftRules &rules) { return a[0].string == rules.name; });

    if (g == std::end(gifts)) {
        err = "there is no reward \"" + a[0].string + "\"";
        return false;
    }
    const size_t before = g->names_something ? 2 : 1;
    const bool sized = a.size() == before + 1 || (a.size() == before && g->amount_unsaid >= 0);
    const bool numbers = std::all_of(a.begin() + 1, a.end(),
                                     [](const TomlValue &v) { return toml_is_number(v, 0, QUEST_AMOUNT_MAX); });

    if (sized && numbers) {
        r = {g->gift, g->names_something ? (int)a[1].integer : 0,
             a.size() > before ? (int)a[before].integer : g->amount_unsaid};
    }
    if (!sized || !numbers || !g->right(r, world)) {
        err = std::string("\"") + g->name + "\": not a reward (no such number, or one too many or too few)";
        return false;
    }
    return true;
}

/* ---- the texts: a row per line, so that a file can be read ---- */

std::string text_rows(const char *key, const std::string &text)
{
    std::string t = std::string(key) + " = [\n";

    if (text.empty()) {
        return "";
    }
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());

        t += "  " + toml_quote(text.substr(at, end - at)) + ",\n";
        at = end + 1;
    }
    return t + "]\n";
}

bool read_text(const TomlValue &v, std::string &text)
{
    text.clear();
    if (v.type != TomlValue::Type::array) {
        return false;
    }
    for (size_t i = 0; i < v.array.size(); i++) {
        if (!toml_is_text(v.array[i]) || v.array[i].string.find('\n') != std::string::npos) {
            return false;
        }
        text += (i ? "\n" : "") + v.array[i].string;
    }
    return !text.empty() && text.size() <= QUEST_TEXT_MAX;
}

/* ---- the file's keys ---- */

const char *const repeats[] = {"never", "always", "hours", "until_known", "trade"}; /* by QuestRepeat */

std::string number_list(const std::vector<int> &list)
{
    std::string s;

    for (int n : list) {
        s += (s.empty() ? "" : ", ") + std::to_string(n);
    }
    return "[" + s + "]";
}

bool read_numbers(const TomlValue &v, std::vector<int> &out)
{
    out.clear();
    for (const TomlValue &n : v.array) {
        if (!toml_is_number(n, 1, QUEST_NUMBER_MAX)) {
            return false;
        }
        out.push_back((int)n.integer);
    }
    return v.type == TomlValue::Type::array && !out.empty();
}

template <class Row>
bool read_rows(const TomlValue &v, const QuestWorld &world, std::vector<Row> &out,
               bool (*read)(const TomlValue &, const QuestWorld &, Row &, std::string &), std::string &err)
{
    out.clear();
    if (v.type != TomlValue::Type::array || v.array.empty() || v.array.size() > QUEST_OBJECTIVES_MAX) {
        err = "1 to " + std::to_string(QUEST_OBJECTIVES_MAX) + " rows";
        return false;
    }
    for (const TomlValue &row : v.array) {
        out.emplace_back();
        if (!read(row, world, out.back(), err)) {
            return false;
        }
    }
    return true;
}

/* reads a key's value; false with the reason, "" = the wrong type or out of range */
using KeyReader = bool (*)(const TomlValue &v, const QuestWorld &world, Quest &q, std::string &err);

template <int Quest::*field> bool read_rank(const TomlValue &v, const QuestWorld &, Quest &q, std::string &)
{
    q.*field = (int)v.integer;
    return toml_is_number(v, 0, RANKS - 1);
}
template <int Quest::*field> bool read_npc(const TomlValue &v, const QuestWorld &world, Quest &q, std::string &err)
{
    q.*field = toml_is_number(v, 1, QUEST_AMOUNT_MAX) ? (int)v.integer : 0;
    err = "there is no such NPC on the map";
    return q.*field && world.npc(q.*field);
}
template <std::string Quest::*field> bool read_lines(const TomlValue &v, const QuestWorld &, Quest &q, std::string &err)
{
    err = "a list of lines, together at most " + std::to_string(QUEST_TEXT_MAX) + " bytes";
    return read_text(v, q.*field);
}

const struct {
    const char *key;
    KeyReader read;
} keys[] = {
        {"title",
         [](const TomlValue &v, const QuestWorld &, Quest &q, std::string &err) {
             q.title = v.string;
             err = "1 to " + std::to_string(QUEST_TITLE_MAX) + " bytes";
             return toml_is_text(v) && !q.title.empty() && q.title.size() <= QUEST_TITLE_MAX;
         }},
        {"giver", read_npc<&Quest::giver>},
        {"ender", read_npc<&Quest::ender>},
        {"rank", read_rank<&Quest::rank>},
        {"least_rank", read_rank<&Quest::least_rank>},
        {"after",
         [](const TomlValue &v, const QuestWorld &, Quest &q, std::string &) { return read_numbers(v, q.after); }},
        {"not_with",
         [](const TomlValue &v, const QuestWorld &, Quest &q, std::string &) { return read_numbers(v, q.not_with); }},
        {"repeat",
         [](const TomlValue &v, const QuestWorld &, Quest &q, std::string &err) {
             const auto r = std::find(std::begin(repeats), std::end(repeats), v.string);

             err = "\"never\", \"always\", \"hours\", \"until_known\" or \"trade\"";
             if (!toml_is_text(v) || r == std::end(repeats)) {
                 return false;
             }
             q.repeat = (QuestRepeat)(r - std::begin(repeats));
             return true;
         }},
        {"repeat_hours",
         [](const TomlValue &v, const QuestWorld &, Quest &q, std::string &) {
             q.repeat_hours = (int)v.integer;
             return toml_is_number(v, 1, 24 * 365);
         }},
        {"offer", read_lines<&Quest::offer>},
        {"underway", read_lines<&Quest::underway>},
        {"done", read_lines<&Quest::done>},
        {"objectives", [](const TomlValue &v, const QuestWorld &world, Quest &q,
                          std::string &err) { return read_rows(v, world, q.objectives, read_objective, err); }},
        {"rewards", [](const TomlValue &v, const QuestWorld &world, Quest &q,
                       std::string &err) { return read_rows(v, world, q.rewards, read_reward, err); }},
        {"choice", [](const TomlValue &v, const QuestWorld &world, Quest &q,
                      std::string &err) { return read_rows(v, world, q.choice, read_reward, err); }},
};

/* the most of the ones to choose from, and all of the others */
int items_given(const Quest &q)
{
    const auto items = [](const QuestReward &r) {
        return r.gift == QuestGift::item ? r.amount : 0;
    };
    int all = 0, most = 0;

    for (const QuestReward &r : q.rewards) {
        all += items(r);
    }
    for (const QuestReward &r : q.choice) {
        most = std::max(most, items(r));
    }
    return all + most;
}

int items_asked(const Quest &q)
{
    int all = 0;

    for (const QuestObjective &o : q.objectives) {
        all += o.item && o.goal != QuestGoal::use ? o.count : 0;
    }
    return all;
}

/* what must fit together in one quest; "" = all is well */
std::string whole_quest(const Quest &q)
{
    const auto teaches = [](const QuestReward &r) {
        return r.gift == QuestGift::skill;
    };

    if (q.title.empty() || !q.giver || q.offer.empty() || q.done.empty() || q.objectives.empty()) {
        return "a quest needs a title, a giver, the texts offer and done, and objectives";
    }
    if ((q.repeat == QuestRepeat::hours) != (q.repeat_hours != 0)) {
        return "repeat_hours goes with repeat = \"hours\"";
    }
    if (q.repeat == QuestRepeat::until_known && std::none_of(q.rewards.begin(), q.rewards.end(), teaches)) {
        return "repeat = \"until_known\" needs a skill among the rewards";
    }
    if (std::any_of(q.objectives.begin(), q.objectives.end(),
                    [](const QuestObjective &o) { return o.goal == QuestGoal::deliver; }) &&
        q.ender == q.giver) {
        return "what is to be delivered goes to another NPC: it needs an ender";
    }
    /* two rows would both count the same ones */
    for (auto o = q.objectives.begin(); o != q.objectives.end(); ++o) {
        if ((o->goal == QuestGoal::bring || o->goal == QuestGoal::points) &&
            std::any_of(q.objectives.begin(), o,
                        [&o](const QuestObjective &x) { return x.goal == o->goal && x.item == o->item; })) {
            return "\"" + o->text + "\": asked for twice";
        }
    }
    if (q.repeat == QuestRepeat::trade &&
        (q.ender != q.giver || !std::all_of(q.objectives.begin(), q.objectives.end(), [](const QuestObjective &o) {
             return o.goal == QuestGoal::bring || o.goal == QuestGoal::points;
         }))) {
        return "a trade is with one NPC, for \"bring\" and \"points\" only";
    }
    if (items_asked(q) > MAXINV || items_given(q) > MAXINV) {
        return "a backpack holds " + std::to_string(MAXINV) + " items: it asks for more, or gives more";
    }
    return "";
}

} // namespace

bool quest_goal_takes(QuestGoal goal, const std::string &key)
{
    const std::vector<const ObjectiveKey *> &its = rules_of(goal).keys;

    return std::any_of(its.begin(), its.end(), [&key](const ObjectiveKey *k) { return key == k->word; });
}

QuestWorld any_quest_world()
{
    const auto yes = [](int) {
        return true;
    };

    return {.npc = yes,
            .kind = yes,
            .item = yes,
            .quest_item = yes,
            .placed_item = yes,
            .area = [](const std::string &) { return true; },
            .character_name = nullptr,
            .item_name = nullptr};
}

std::string quest_toml(const Quest &q, const QuestWorld &world)
{
    const auto name = [&world](int n) {
        return world.character_name ? " # " + world.character_name(n) : std::string();
    };
    std::string t = "# quest " + std::to_string(q.number) + "\ntitle = " + toml_quote(q.title) + "\n";

    t += "giver = " + std::to_string(q.giver) + name(q.giver) + "\n";
    if (q.ender != q.giver) {
        t += "ender = " + std::to_string(q.ender) + name(q.ender) + "\n";
    }
    t += "rank = " + std::to_string(q.rank) + "\n";
    if (q.least_rank) {
        t += "least_rank = " + std::to_string(q.least_rank) + "\n";
    }
    if (!q.after.empty()) {
        t += "after = " + number_list(q.after) + "\n";
    }
    if (!q.not_with.empty()) {
        t += "not_with = " + number_list(q.not_with) + "\n";
    }
    if (q.repeat != QuestRepeat::never) {
        t += std::string("repeat = \"") + repeats[(int)q.repeat] + "\"\n";
    }
    if (q.repeat_hours) {
        t += "repeat_hours = " + std::to_string(q.repeat_hours) + "\n";
    }
    t += text_rows("offer", q.offer) + text_rows("underway", q.underway) + text_rows("done", q.done);
    t += "objectives = [\n";
    for (const QuestObjective &o : q.objectives) {
        t += objective_row(o, world);
    }
    t += "]\n";
    for (const auto &[key, list] : {std::pair{"rewards", &q.rewards}, std::pair{"choice", &q.choice}}) {
        if (list->empty()) {
            continue;
        }
        t += std::string(key) + " = [\n";
        for (const QuestReward &r : *list) {
            t += reward_row(r, world);
        }
        t += "]\n";
    }
    return t;
}

std::string quest_file_name(const Quest &q)
{
    return content_file_name(4, q.number, q.title);
}

bool quest_from_toml(const TomlTable &t, int number, const QuestWorld &world, Quest &q, std::string &err)
{
    q = {};
    q.number = number;
    if (number < 1 || number > QUEST_NUMBER_MAX) {
        err = "the number is 1 to " + std::to_string(QUEST_NUMBER_MAX);
        return false;
    }
    for (const auto &[key, value] : t) {
        const auto k =
                std::find_if(std::begin(keys), std::end(keys), [&key](const auto &row) { return key == row.key; });
        std::string why;

        if (k == std::end(keys)) {
            err = "unknown key: " + key;
            return false;
        }
        if (!k->read(value, world, q, why)) {
            err = key + ": " + (why.empty() ? "not a value for it" : why);
            return false;
        }
    }
    if (!q.ender) {
        q.ender = q.giver;
    }
    err = whole_quest(q);
    return err.empty();
}

bool check_quest_links(const std::vector<Quest> &quests, std::string &err)
{
    std::map<int, const Quest *> by_number;
    std::map<int, bool> settled; /* false while what it waits for is being followed */

    for (const Quest &q : quests) {
        by_number[q.number] = &q;
    }
    for (const Quest &q : quests) {
        for (const std::vector<int> *list : {&q.after, &q.not_with}) {
            for (int n : *list) {
                if (!by_number.count(n)) {
                    err = "quest " + std::to_string(q.number) + " names quest " + std::to_string(n) +
                          ", which does not exist";
                    return false;
                }
            }
        }
    }
    std::map<int, int> collected; /* quest item, whose */
    for (const Quest &q : quests) {
        for (const QuestObjective &o : q.objectives) {
            if (is_quest_items(o.goal) && !collected.emplace(o.item, q.number).second) {
                err = "quests " + std::to_string(collected[o.item]) + " and " + std::to_string(q.number) +
                      " both use item " + std::to_string(o.item) + ": each needs one of its own";
                return false;
            }
        }
    }
    const std::function<bool(const Quest &)> follow = [&](const Quest &q) {
        const auto [at, first] = settled.emplace(q.number, false);

        if (!first) {
            return at->second;
        }
        for (int n : q.after) {
            if (!follow(*by_number[n])) {
                return false;
            }
        }
        settled[q.number] = true;
        return true;
    };

    for (const Quest &q : quests) {
        if (!follow(q)) {
            err = "quest " + std::to_string(q.number) + " can never be offered: the quests before it wait for it";
            return false;
        }
    }
    return true;
}
