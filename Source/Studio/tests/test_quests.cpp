/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The quests: their files, undo and saving, what is said about a wrong one, and the workspace. */
#include "sitting.h"
#include "world/map_check.h"
#include "world/npc_kinds.h"
#include "world/quests.h"

namespace {

int kind_index(const MapData &map, int number)
{
    const int i = map.npc_index(number);

    REQUIRE(i >= 0);
    return i;
}

bool has_line(const std::vector<std::string> &lines, const std::string &part)
{
    return std::any_of(lines.begin(), lines.end(),
                       [&part](const std::string &s) { return s.find(part) != std::string::npos; });
}

/* the village's own files, so that a save has something to compare with */
struct Folder {
    Scratch s{"studio-test-quests"};
    MapData map;
    Editor ed{map};

    Folder()
    {
        village(map);
        ed.reset();
        fs::create_directories(s.dir / "map");
        fs::create_directories(s.dir / "quests");
        std::ofstream(file(3)) << quest_toml(map.quests.at(3), quest_world(map));
    }
    fs::path file(int number) const
    {
        return s.dir / "quests" / quest_file_name(map.quests.at(number));
    }
    int save()
    {
        std::string err;
        int written = 0;

        REQUIRE_MESSAGE(ed.history.save(s.dir.string(), plain_ids(), err, written), err);
        return written;
    }
    std::map<int, Quest> on_disk() const
    {
        std::map<int, Quest> out;
        std::string err;

        REQUIRE_MESSAGE(load_quests(s.dir / "quests", out, err), err);
        return out;
    }
};

} // namespace

TEST_CASE("quests: the game's own have nothing wrong and are written as they were read")
{
    MapData map;
    std::string err;

    REQUIRE_MESSAGE(map.load(CONTENT, real_ids(), err), err);
    const QuestWorld world = quest_world(map);
    const QuestProblems wrong = quest_problems(map.quests, world);

    CHECK_FALSE(map.quests.empty());
    CHECK(wrong.none());
    for (const auto &[number, q] : map.quests) {
        CHECK(slurp(fs::path(CONTENT) / "quests" / quest_file_name(q)) == quest_toml(q, world));
    }
}

TEST_CASE("quests: an edit is saved in its file and can be undone")
{
    Folder f;
    const std::string before = slurp(f.file(3));
    const fs::path old_file = f.file(3);
    Quest q = f.map.quests.at(3);

    q.title = "The Ring";
    f.ed.put_quest(q);
    CHECK(f.ed.history.quests_changed());
    CHECK(has_line(f.ed.history.unsaved_files(), "Quest 3: The Ring"));
    CHECK(f.save() == 1);
    CHECK_FALSE(f.ed.history.dirty());
    CHECK_FALSE(fs::exists(old_file)); /* the name is the title's */
    CHECK(f.on_disk() == f.map.quests);
    f.ed.history.undo();
    CHECK(f.map.quests.at(3).title == "The Lost Ring");
    CHECK(f.save() == 1);
    CHECK(slurp(old_file) == before);
}

TEST_CASE("quests: a deleted one loses its file, and undo brings it back")
{
    Folder f;
    const fs::path file = f.file(3);

    f.ed.delete_quest(3);
    CHECK(f.map.quests.empty());
    CHECK(has_line(f.ed.history.unsaved_files(), "Quest removed 3"));
    f.save();
    CHECK_FALSE(fs::exists(file));
    f.ed.history.undo();
    CHECK(f.map.quests.contains(3));
}

TEST_CASE("quests: one the server would refuse is not saved, the others are")
{
    Folder f;
    const std::string before = slurp(f.file(3));
    Quest good = f.map.quests.at(3), bad = good, fresh;

    good.number = 4;
    good.objectives = {{.goal = QuestGoal::kill, .text = "Skeletons killed", .count = 2, .kinds = {1024}}};
    bad.rewards = {{QuestGift::item, 12345, 1}};
    fresh.number = 5;
    fresh.title = "New quest";
    f.ed.put_quest(good);
    f.ed.put_quest(bad);
    f.ed.put_quest(fresh);
    CHECK(f.save() == 1);
    CHECK(f.ed.history.held_back().find("quest 3: ") != std::string::npos);
    CHECK(f.ed.history.held_back().find("quest 5: it still needs an NPC who gives it") != std::string::npos);
    CHECK(f.ed.history.dirty());
    const std::map<int, Quest> saved = f.on_disk();

    CHECK(saved.size() == 2);
    CHECK(saved.at(4) == good);
    CHECK(slurp(f.file(3)) == before);
    /* put right, it is saved too */
    bad.rewards = {{QuestGift::item, 57, 1}};
    f.ed.put_quest(bad);
    f.ed.delete_quest(5);
    CHECK(f.save() == 1);
    CHECK(f.ed.history.held_back().empty());
    CHECK_FALSE(f.ed.history.dirty());
    CHECK(f.on_disk() == f.map.quests);
}

TEST_CASE("quests: two that wait for each other are not saved")
{
    Folder f;
    Quest one = f.map.quests.at(3), two = one;

    two.number = 4;
    two.objectives = {{.goal = QuestGoal::talk, .text = "The oracle", .npcs = {8}}};
    two.after = {3};
    one.after = {4};
    f.ed.put_quest(two);
    f.ed.put_quest(one);
    CHECK(f.save() == 0);
    CHECK_FALSE(f.ed.history.held_back().empty());
    CHECK(f.on_disk().size() == 1);
}

TEST_CASE("quests: one whose NPC went away is still read, and the check of the map names it")
{
    Folder f;

    CHECK(check_map(f.map, nullptr).size() == 0);
    f.map.npcs[(size_t)kind_index(f.map, 5)].deleted = true;
    CHECK(f.on_disk().at(3).giver == 5);
    CHECK_FALSE(quest_problem(f.map.quests.at(3), quest_world(f.map)).empty());
    std::vector<std::string> found;

    for (const MapIssue &i : check_map(f.map, nullptr)) {
        found.push_back(i.text);
    }
    CHECK(has_line(found, "Quest 3 (The Lost Ring): Given by: "));
}

TEST_CASE("quests: a file that is no quest is an error that names it")
{
    Folder f;
    std::map<int, Quest> out;
    std::string err;

    std::ofstream(f.s.dir / "quests" / "0009-x.toml") << "title = 5\n";
    CHECK_FALSE(load_quests(f.s.dir / "quests", out, err));
    CHECK(err.find("0009-x.toml") != std::string::npos);
}

TEST_CASE("an NPC and a kind know the quests that need them")
{
    MapData map;

    village(map);
    CHECK(has_line(character_users(map, 5), "quest 3 (The Lost Ring)"));
    CHECK(has_line(character_users(map, 1024), "quest 3 (The Lost Ring)"));
    CHECK_FALSE(has_line(character_users(map, 6), "quest"));
}

TEST_CASE("a quest item is made from an item: its look, and nothing it can do")
{
    MapData map;
    Editor ed(map);
    std::string err;

    village(map);
    ed.reset();
    const int made = ed.make_quest_item(800, err); /* a sword that can be worn */

    REQUIRE(made >= 0);
    const ItemTemplate &t = map.item_templates[(size_t)made];

    CHECK(t.name == "Short Sword");
    CHECK(quest_world(map).quest_item(t.number));
    CHECK_FALSE(quest_world(map).item(t.number));
    CHECK(table_int(t.table, "placement") == 0);
    ed.history.undo();
    CHECK(map.item_templates[(size_t)made].deleted);
    CHECK(ed.make_quest_item(4711, err) == -1);
    CHECK_FALSE(err.empty());
}

TEST_CASE("the Quests workspace: one is chosen, retitled, given more to do and undone")
{
    Sitting s(Workspace::Quests);
    std::map<int, Quest> &quests = s.map().quests;

    CHECK(s.picks().quests.chosen == 3); /* the first */
    CHECK(s.screen->shows("No problems found."));
    s.screen->type("##title", "The Ring");
    CHECK(quests.at(3).title == "The Ring");
    s.screen->type("##line", "His ring");
    CHECK(quests.at(3).objectives[0].text == "His ring");
    s.screen->type("##count", "4");
    CHECK(quests.at(3).objectives[0].count == 4);
    s.desk->editor.history.undo();
    s.screen->frame();
    CHECK(quests.at(3).objectives[0].count == 1);
    CHECK(s.picks().quests.form == quests.at(3)); /* the form follows */
}

TEST_CASE("the Quests workspace: the largest reward a file can hold is kept when something else is edited")
{
    Sitting s(Workspace::Quests);
    std::map<int, Quest> &quests = s.map().quests;

    quests.at(3).rewards = {{QuestGift::exp, 0, QUEST_AMOUNT_MAX}};
    REQUIRE(quest_problems(quests, quest_world(s.map())).none());
    s.screen->frame();
    s.screen->type("##title", "The Ring");
    CHECK(quests.at(3).title == "The Ring");
    CHECK(quests.at(3).rewards[0].amount == QUEST_AMOUNT_MAX);
}

TEST_CASE("the Quests workspace: a new one says what it needs, and is deleted again")
{
    Sitting s(Workspace::Quests);
    std::map<int, Quest> &quests = s.map().quests;

    s.screen->click("New quest");
    s.screen->frame();
    REQUIRE(quests.contains(1));
    CHECK(s.picks().quests.chosen == 1);
    CHECK(s.screen->shows("It still needs an NPC who gives it"));
    s.screen->click("Add an objective");
    s.screen->frame();
    REQUIRE(quests.at(1).objectives.size() == 1);
    s.screen->click("Duplicate");
    s.screen->frame();
    CHECK(s.picks().quests.chosen == 2);
    CHECK(quests.at(2).objectives == quests.at(1).objectives);
    s.screen->click("Delete");
    s.screen->frame();
    CHECK_FALSE(quests.contains(2));
    CHECK(s.picks().quests.chosen == 3);
    CHECK(s.said("Deleted quest 2"));
}

TEST_CASE("the Quests workspace: a monster class goes by its name")
{
    Sitting s(Workspace::Quests);
    std::map<int, Quest> &quests = s.map().quests;
    Quest q = quests.at(3);

    q.objectives[0].goal = QuestGoal::kill;
    q.objectives[0].item = 0;
    s.desk->editor.put_quest(q);
    s.screen->frame();
    CHECK(s.screen->shows("(No class)"));
    q.objectives[0].monster_class = 2; /* (a test cannot open the list) */
    s.desk->editor.put_quest(q);
    s.screen->frame();
    CHECK(s.screen->shows("2  Thief"));
}

TEST_CASE("the Quests workspace: the ordinary item a quest's stands for is shown, for what is collected only")
{
    Sitting s(Workspace::Quests);
    Quest q = s.map().quests.at(3);

    REQUIRE(q.objectives[0].goal == QuestGoal::collect);
    CHECK(s.screen->shows("Instead of"));
    CHECK(s.screen->shows("(No ordinary item)"));
    const auto ordinary =
            std::find_if(s.map().item_templates.begin(), s.map().item_templates.end(),
                         [&](const auto &t) { return !t.deleted && quest_world(s.map()).item(t.number); });
    REQUIRE(ordinary != s.map().item_templates.end());
    q.objectives[0].instead_of = ordinary->number;
    s.desk->editor.put_quest(q);
    s.screen->frame();
    CHECK_FALSE(s.screen->shows("(No ordinary item)"));
    CHECK(s.screen->shows(ordinary->name + " (" + std::to_string(ordinary->number) + ")"));
    CHECK(s.screen->shows("No problems found."));
    s.screen->type("##line", "His ring"); /* another field, and it stays */
    CHECK(s.map().quests.at(3).objectives[0].instead_of == ordinary->number);
    turn_into(q.objectives[0], QuestGoal::deliver);
    s.desk->editor.put_quest(q);
    s.screen->frame();
    CHECK_FALSE(s.screen->shows("Instead of"));
}

TEST_CASE("quests: another type of objective keeps only what fits it")
{
    QuestObjective o = {.goal = QuestGoal::collect,
                        .text = "Rings",
                        .count = 3,
                        .item = 900,
                        .kinds = {1024},
                        .group = 7,
                        .area = "Temple",
                        .things = {20},
                        .chance = 50,
                        .instead_of = 901};

    turn_into(o, QuestGoal::kill);
    CHECK(o ==
          QuestObjective{
                  .goal = QuestGoal::kill, .text = "Rings", .count = 3, .kinds = {1024}, .group = 7, .area = "Temple"});
    turn_into(o, QuestGoal::explore);
    CHECK(o == QuestObjective{.goal = QuestGoal::explore, .text = "Rings", .area = "Temple"});
}

TEST_CASE("the Quests workspace shows the giver on the map")
{
    Sitting s(Workspace::Quests);

    s.screen->click("Show Geoffrey on the map");
    s.screen->frame();
    CHECK(s.desk->workspace == Workspace::Npcs);
    REQUIRE(s.picks().npcs.selected >= 0);
    CHECK(s.map().npcs[(size_t)s.picks().npcs.selected].number == 5);
}
