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
 * The quests and the players' quests (game().quests) in world.db (storage/db/quests_db.h), and the quest log by itself.
 */
#include "testutil.h"
#include "fixture.h"

#include <string>
#include <vector>

#include "app/game.h"
#include "core/server.h"
#include "game/quests/quests.h"
#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/quests_db.h"

namespace {

struct TestDb {
    Db db;

    TestDb()
    {
        std::string msg;

        REQUIRE(db.open("test.db", true));
        REQUIRE(db_migrate(db, msg));
    }
    /* what a table sees as changed, written as the snapshot writer does; how many changes that were */
    size_t write_changes(SlotTable &table)
    {
        std::vector<Change> changes;
        Transaction tx(db);

        table.diff(changes);
        REQUIRE(table.write(db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
        return changes.size();
    }
};

Quest rats(int number, int giver, int ender)
{
    Quest q;

    q.number = number;
    q.title = "Rats";
    q.giver = giver;
    q.ender = ender;
    q.offer = "Kill them.\nAll of them.";
    q.done = "Thanks.";
    q.objectives = {{.goal = QuestGoal::kill, .text = "Rats killed", .count = 8, .kinds = {100}, .area = "Nowhere"}};
    q.rewards = {{QuestGift::item, 4000, 2}};
    return q;
}

} // namespace

TEST_CASE("quests: the book finds a quest by its number and by the NPCs it begins and ends with")
{
    const QuestBook book({rats(9, 5, 6), rats(2, 5, 5)});

    REQUIRE(book.find(9));
    CHECK(book.find(9)->ender == 6);
    CHECK(book.find(3) == nullptr);
    CHECK(book.of_npc(5) == std::vector<int>{2, 9});
    CHECK(book.of_npc(6) == std::vector<int>{9});
    CHECK(book.of_npc(7).empty());
}

TEST_CASE("quests: world.db keeps the book as it is, and a change reaches it")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    QuestBook book, back;
    EncodedTable table = quests_table(book);

    CHECK(quests_table(back).load_all(t.db, nullptr) == 0); /* a world from before the quests has none */
    CHECK(t.write_changes(table) == 0);
    book = QuestBook({rats(2, 5, 5), rats(9, 5, 6)});
    CHECK(t.write_changes(table) == 1);
    CHECK(t.write_changes(table) == 0);
    REQUIRE(quests_table(back).load_all(t.db, nullptr) == 1);
    CHECK(back == book);
}

TEST_CASE("quests: world.db keeps each player's quests, and a change writes that player's only")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    QuestLog log, back;
    PlayerQuestsTable table(log);
    const Character ann(3), ben(4);

    CHECK(t.write_changes(table) == 0);
    log.entry(ann, 9) = {.quest = 9, .underway = true, .counts = {3, 0, 12}, .times_done = 2, .last_done = 5000000000};
    log.entry(ann, 2) = {.quest = 2, .underway = false, .counts = {}, .times_done = 1, .last_done = 7};
    log.entry(ben, 9).underway = true;
    CHECK(t.write_changes(table) == 2);
    CHECK(t.write_changes(table) == 0);
    REQUIRE(PlayerQuestsTable(back).load_all(t.db, nullptr) == 1);
    CHECK(back.players() == log.players());

    log.entry(ben, 9).counts = {1};
    CHECK(t.write_changes(table) == 1);
    log.forget_player(ann);
    CHECK(t.write_changes(table) == 1);
    QuestLog after;
    REQUIRE(PlayerQuestsTable(after).load_all(t.db, nullptr) == 1);
    CHECK(after.of(ann).empty());
    REQUIRE(after.of(ben).size() == 1);
    CHECK(after.of(ben)[0].counts == std::vector<int>{1});
}

TEST_CASE("quests: a whole save has what the log has, not what was there before")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    QuestLog log, back;
    PlayerQuestsTable table(log);

    log.entry(Character(3), 9).underway = true;
    REQUIRE(table.save_all(t.db));
    log.forget_player(Character(3));
    log.entry(Character(4), 2).times_done = 1;
    REQUIRE(table.save_all(t.db));
    CHECK(t.write_changes(table) == 0); /* it is what was saved */
    REQUIRE(PlayerQuestsTable(back).load_all(t.db, nullptr) == 1);
    CHECK(back.players() == log.players());
}

TEST_CASE("quests: a player's log has one state for each quest, by number, until it is forgotten")
{
    QuestLog log;
    const Character ann(3), ben(4);

    CHECK(log.find(ann, 9) == nullptr);
    log.entry(ann, 9).times_done = 1;
    log.entry(ann, 2).underway = true;
    log.entry(ann, 9).times_done++;
    log.entry(ben, 9).underway = true;
    REQUIRE(log.of(ann).size() == 2);
    CHECK(log.of(ann)[0].quest == 2);
    REQUIRE(log.find(ann, 9));
    CHECK(log.find(ann, 9)->times_done == 2);

    log.forget(ann, 9);
    CHECK(log.find(ann, 9) == nullptr);
    CHECK(log.find(ann, 2) != nullptr);
    CHECK(log.find(ben, 9) != nullptr);

    log.forget_unknown(QuestBook({rats(9, 5, 5)})); /* quest 2 is not in the book */
    CHECK(log.of(ann).empty());
    CHECK(log.players().size() == 1);
    CHECK(log.find(ben, 9) != nullptr);
}
