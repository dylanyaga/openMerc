/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The quest files (Common/quest_text.h): what they may say, what is refused, and that a written file reads as the same
 * quest.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "Common/quest_text.h"

namespace {

/* a world with the NPCs 1 to 9, the kinds 100 to 109, the items 200 to 209, the quest items 210 to 219,
   the placed items 5000 to 5009 and an area "The Cellar" */
QuestWorld small_world()
{
    return {.npc = [](int n) { return n >= 1 && n <= 9; },
            .kind = [](int n) { return n >= 100 && n <= 109; },
            .item = [](int n) { return n >= 200 && n <= 209; },
            .quest_item = [](int n) { return n >= 210 && n <= 219; },
            .placed_item = [](int n) { return n >= 5000 && n <= 5009; },
            .area = [](const std::string &name) { return name == "The Cellar"; },
            .character_name = [](int n) { return n < 100 ? "Jamil" : "Rat"; },
            .item_name = [](int) { return "Amulet"; }};
}

const char *const PLAIN = "title = \"Rats\"\ngiver = 1\noffer = [\"Kill them.\"]\ndone = [\"Thanks.\"]\n";
const char *const RATS = "objectives = [[\"kill\", \"Rats killed\", 8, \"kind\", 100]]\n";

/* what is wrong with a quest's file, "" when nothing is; the quest goes to q */
std::string read_quest(const std::string &text, Quest &q, int number = 7)
{
    TomlTable t;
    std::string err;

    if (!toml_parse(text, t, err)) {
        return "toml: " + err;
    }
    return quest_from_toml(t, number, small_world(), q, err) ? "" : err.empty() ? "?" : err;
}

std::string wrong_with(const std::string &text, int number = 7)
{
    Quest q;

    return read_quest(text, q, number);
}

bool has(const std::string &text, const std::string &part)
{
    INFO("in: ", text);
    INFO("missing: ", part);
    const bool found = text.find(part) != std::string::npos;
    CHECK(found);
    return found;
}

} // namespace

TEST_CASE("a quest's file: the least it says, and what that means")
{
    Quest q;

    REQUIRE(read_quest(std::string(PLAIN) + RATS, q) == "");
    CHECK(q.number == 7);
    CHECK(q.title == "Rats");
    CHECK(q.giver == 1);
    CHECK(q.ender == 1); /* the giver, when no other is named */
    CHECK(q.rank == 0);
    CHECK(q.repeat == QuestRepeat::never);
    REQUIRE(q.objectives.size() == 1);
    CHECK(q.objectives[0].goal == QuestGoal::kill);
    CHECK(q.objectives[0].text == "Rats killed");
    CHECK(q.objectives[0].count == 8);
    CHECK(q.objectives[0].kinds == std::vector<int>{100});
    CHECK(q.rewards.empty());
}

TEST_CASE("a quest's file: everything it can say reads the same again when it is written")
{
    Quest q, again;

    q.number = 7;
    q.title = "The \"stolen\" amulet";
    q.giver = 1;
    q.ender = 2;
    q.rank = 3;
    q.least_rank = 1;
    q.after = {4, 5};
    q.not_with = {6};
    q.repeat = QuestRepeat::hours;
    q.repeat_hours = 20;
    q.offer = "First line.\n\nAfter an empty one.";
    q.underway = "Well?";
    q.done = "Good.";
    q.objectives = {{.goal = QuestGoal::kill,
                     .text = "Rats killed",
                     .count = 8,
                     .kinds = {100, 101},
                     .npcs = {3},
                     .monster_class = 2,
                     .group = 27,
                     .area = "The Cellar"},
                    {.goal = QuestGoal::bring, .text = "Amulet", .count = 1, .item = 200},
                    {.goal = QuestGoal::collect,
                     .text = "Tails",
                     .count = 4,
                     .item = 210,
                     .kinds = {100},
                     .area = "The Cellar",
                     .things = {5000, 5001},
                     .chance = 30,
                     .instead_of = 200},
                    {.goal = QuestGoal::deliver, .text = "Letter", .count = 1, .item = 211},
                    {.goal = QuestGoal::talk, .text = "Speak with Jamil", .npcs = {4}},
                    {.goal = QuestGoal::explore, .text = "Cellar found", .area = "The Cellar"},
                    {.goal = QuestGoal::use, .text = "Candles lit", .count = 2, .item = 201, .things = {5002, 5003}}};
    q.rewards = {{QuestGift::exp, 0, 68},   {QuestGift::gold, 0, 500},  {QuestGift::item, 201, 1},
                 {QuestGift::item, 202, 3}, {QuestGift::skill, 19, 31}, {QuestGift::skill, 12, 0}};
    q.choice = {{QuestGift::item, 203, 1}, {QuestGift::item, 204, 1}};

    const std::string text = quest_toml(q, small_world());

    INFO(text);
    REQUIRE(read_quest(text, again) == "");
    CHECK(again == q);
    CHECK(quest_file_name(q) == "0007-the-stolen-amulet.toml");
    /* the numbers are explained to whoever reads the file */
    has(text, "giver = 1 # Jamil\n");
    has(text, "\"kind\", 100, \"kind\", 101, \"npc\", 3, \"class\", 2, \"group\", 27, \"area\", \"The Cellar\"], # "
              "Rat, Rat, Jamil");
    has(text,
        "[\"collect\", \"Tails\", 4, \"item\", 210, \"instead_of\", 200, \"kind\", 100, \"area\", \"The Cellar\", "
        "\"chest\", 5000, \"chest\", 5001, \"chance\", 30], # Amulet, Amulet, Rat");
    has(text, "[\"skill\", 12], # Bartering\n");
}

TEST_CASE("a quest's file: what is wrong is refused, and the reason names it")
{
    const std::string plain = PLAIN, good = plain + RATS;
    const auto objective = [&plain](const std::string &row) {
        return wrong_with(plain + "objectives = [" + row + "]\n");
    };
    const auto reward = [&good](const std::string &row) {
        return wrong_with(good + "rewards = [" + row + "]\n");
    };

    REQUIRE(wrong_with(good) == "");
    has(wrong_with(good, 0), "number");
    has(wrong_with(good, QUEST_NUMBER_MAX + 1), "number");
    has(wrong_with(good + "colour = 1\n"), "unknown key: colour");
    has(wrong_with(plain), "objectives");
    has(wrong_with(std::string("giver = 1\noffer = [\"a\"]\ndone = [\"b\"]\n") + RATS), "title");
    has(wrong_with(std::string("title = \"") + std::string(QUEST_TITLE_MAX + 1, 'x') + "\"\n"), "title:");
    has(wrong_with("giver = 100\n"), "giver: there is no such NPC"); /* a kind stands nowhere */
    has(wrong_with(good + "rank = 24\n"), "rank:");
    has(wrong_with(good + "after = []\n"), "after:");
    has(wrong_with(good + "repeat = \"weekly\"\n"), "repeat:");
    has(wrong_with(good + "repeat = \"hours\"\n"), "repeat_hours");
    has(wrong_with(good + "repeat_hours = 5\n"), "repeat_hours");
    has(wrong_with(good + "repeat = \"until_known\"\nrewards = [[\"exp\", 5]]\n"), "needs a skill");
    has(wrong_with(good + "underway = \"not a list\"\n"), "underway:");
    has(wrong_with(good + "underway = [\"" + std::string(QUEST_TEXT_MAX + 1, 'x') + "\"]\n"), "underway:");

    REQUIRE(objective("[\"bring\", \"Amulet\", 1, \"item\", 200]") == "");
    has(objective(""), "rows");
    has(objective("[\"sing\", \"Songs\", 1]"), "no objective \"sing\"");
    has(objective("[\"kill\", \"Rats\", 1]"), "needs");
    has(objective("[\"kill\", \"Rats\", 0, \"kind\", 100]"), "how many");
    has(objective("[\"kill\", \"\", 1, \"kind\", 100]"), "a line of 1");
    has(objective("[\"kill\", \"Rats\", 1, \"kind\", 5]"), "no such kind"); /* a placed NPC is none */
    has(objective("[\"kill\", \"Rats\", 1, \"kind\"]"), "every row is");
    has(objective("[\"kill\", \"Rats\", 1, \"kind\", 100, \"area\", \"The Attic\"]"), "no such area");
    has(objective("[\"kill\", \"Rats\", 1, \"item\", 200]"), "says nothing about kill");
    has(objective("[\"bring\", \"Amulet\", 1, \"item\", 300]"), "no such item");
    has(objective("[\"bring\", \"Tail\", 1, \"item\", 210]"), "no such item"); /* a quest item can't be brought */
    REQUIRE(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"npc\", 3]") == "");
    REQUIRE(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"chest\", 5000]") == "");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 200, \"npc\", 3]"), "no such quest item");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210]"), "needs"); /* nobody has it */
    has(objective("[\"collect\", \"Tail\", 1, \"npc\", 3]"), "needs");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"chest\", 9]"), "no such placed item");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"npc\", 3, \"chance\", 0]"), "no such chance");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"npc\", 3, \"chance\", 101]"), "no such chance");

    REQUIRE(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"instead_of\", 200, \"npc\", 3]") == "");
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"instead_of\", 211, \"npc\", 3]"),
        "no such item"); /* a quest's */
    has(objective("[\"collect\", \"Tail\", 1, \"item\", 210, \"instead_of\", 200, \"chest\", 5000]"), "needs who");
    has(objective("[\"bring\", \"Amulet\", 1, \"item\", 200, \"instead_of\", 201]"), "says nothing about bring");

    REQUIRE(reward("[\"item\", 200, 2]") == "");
    has(reward("[\"fame\", 5]"), "no reward \"fame\"");
    has(reward("[\"exp\"]"), "\"exp\"");
    has(reward("[\"exp\", 0]"), "\"exp\"");
    has(reward("[\"item\", 300]"), "\"item\"");
    has(reward("[\"item\", 200, 0]"), "\"item\"");
    has(reward("[\"skill\", 50]"), "\"skill\"");
    has(reward("[\"skill\", 12, 12]"), "\"skill\"");
    has(reward("[\"gold\", \"much\"]"), "\"gold\"");

    REQUIRE(objective("[\"talk\", \"Speak with Jamil\", 1, \"npc\", 3]") == "");
    has(objective("[\"talk\", \"Speak with Jamil\", 2, \"npc\", 3]"), "happens once");
    has(objective("[\"talk\", \"Speak with Jamil\", 1]"), "needs");
    REQUIRE(objective("[\"explore\", \"Cellar\", 1, \"area\", \"The Cellar\"]") == "");
    has(objective("[\"explore\", \"Cellar\", 2, \"area\", \"The Cellar\"]"), "happens once");
    has(objective("[\"explore\", \"Cellar\", 1]"), "needs");
    REQUIRE(objective("[\"use\", \"Candles\", 1, \"thing\", 5000, \"thing\", 5001, \"with\", 210]") == "");
    has(objective("[\"use\", \"Candles\", 2, \"thing\", 5000]"), "as many different");
    has(objective("[\"use\", \"Candles\", 1, \"thing\", 9]"), "no such placed item to use");
    has(objective("[\"use\", \"Candles\", 1, \"thing\", 5000, \"with\", 300]"), "no such item");
    has(objective("[\"deliver\", \"Letter\", 1, \"item\", 211]"), "needs an ender");
    REQUIRE(wrong_with(plain + "ender = 2\nobjectives = [[\"deliver\", \"Letter\", 1, \"item\", 211]]\n") == "");
    has(wrong_with(plain + "ender = 2\nobjectives = [[\"deliver\", \"Letter\", 1, \"item\", 200]]\n"),
        "no such quest item");

    /* a trade is settled at once, with one NPC */
    const std::string trade = plain + "repeat = \"trade\"\n";
    REQUIRE(wrong_with(trade +
                       "objectives = [[\"bring\", \"Pie\", 1, \"item\", 200], [\"points\", \"Points\", 6]]\n") == "");
    has(wrong_with(trade + "objectives = [[\"kill\", \"Rats\", 1, \"npc\", 3]]\n"), "a trade is with one NPC");
    has(wrong_with(trade + "ender = 2\nobjectives = [[\"points\", \"Points\", 6]]\n"), "a trade is with one NPC");
    has(wrong_with(plain + "objectives = [[\"points\", \"Points\", 6], [\"points\", \"More\", 6]]\n"),
        "asked for twice");
    has(wrong_with(plain +
                   "objectives = [[\"bring\", \"Pie\", 1, \"item\", 200], [\"bring\", \"Pies\", 2, \"item\", 200]]\n"),
        "asked for twice");
    has(objective("[\"points\", \"Points\", 6, \"item\", 200]"), "says nothing about points");

    /* a backpack holds forty: more could never be handed in, or given */
    REQUIRE(objective("[\"bring\", \"Amulet\", 40, \"item\", 200]") == "");
    has(objective("[\"bring\", \"Amulet\", 41, \"item\", 200]"), "a backpack holds 40");
    has(objective("[\"collect\", \"Tail\", 21, \"item\", 210, \"npc\", 3], [\"bring\", \"Amulet\", 20, \"item\", 200]"),
        "a backpack holds 40");
    REQUIRE(objective("[\"kill\", \"Rats\", 500, \"kind\", 100]") == "");
    has(reward("[\"item\", 200, 40], [\"item\", 201]"), "a backpack holds 40");
    REQUIRE(wrong_with(good + "choice = [[\"item\", 200, 40], [\"item\", 201, 40]]\n") == ""); /* he gets one of them */
}

TEST_CASE("quests that name others: those must exist, and none may wait for itself")
{
    const auto quest = [](int number, std::vector<int> after, std::vector<int> not_with = {}) {
        Quest q;

        q.number = number;
        q.after = std::move(after);
        q.not_with = std::move(not_with);
        return q;
    };
    std::string err;

    CHECK(check_quest_links({quest(1, {}), quest(2, {1}), quest(3, {1, 2}, {1})}, err)); /* two ways to one: fine */
    CHECK(err == "");
    CHECK_FALSE(check_quest_links({quest(1, {9})}, err));
    has(err, "quest 1 names quest 9");
    CHECK_FALSE(check_quest_links({quest(1, {}, {9})}, err));
    has(err, "quest 1 names quest 9");
    CHECK_FALSE(check_quest_links({quest(4, {4})}, err));
    has(err, "quest 4 can never be offered");
    CHECK_FALSE(check_quest_links({quest(1, {3}), quest(2, {1}), quest(3, {2})}, err));
    has(err, "can never be offered");
}

TEST_CASE("quests that collect: a quest item is one quest's, and one row's in it")
{
    const auto quest = [](int number, std::vector<int> items) {
        Quest q;

        q.number = number;
        for (int item : items) {
            q.objectives.push_back({.goal = QuestGoal::collect, .text = "x", .item = item, .kinds = {100}});
        }
        return q;
    };
    std::string err;

    CHECK(check_quest_links({quest(1, {210, 211}), quest(2, {212})}, err));
    CHECK_FALSE(check_quest_links({quest(1, {210}), quest(2, {210})}, err));
    has(err, "quests 1 and 2 both use item 210");
    CHECK_FALSE(check_quest_links({quest(1, {210, 210})}, err));
}
