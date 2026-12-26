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
 * Lab 9 (game/npc/lab9.cpp and the lab's switches and doors in
 * game/items/kinds/doors.cpp): the riddlers' riddles, answers and attempts,
 * the banks of switches that are right or wrong about something, and the
 * doors they open. When a riddler gives up waiting is in test_npc_rules.cpp.
 */
#include "testutil.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "Common/itemdrivers.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/npc/lab9.h"

#include "command_speaker.h"
#include "knowledge_fixture.h"

/* ---- the riddlers ---- */

namespace {

enum {
    ICE,   /* solved by "ice" */
    ECHO,  /* by "echo" or "voice" */
    NUMBER /* another for each riddler */
};

/* a player before the riddler of an area, 0 for the first */
struct Riddled {
    BlankWorld w;
    Speaker ann{{.name = "Ann"}};
    Character riddler = make_npc({.name = "Riddler", .x = ARENA_X + 2});

    explicit Riddled(int area)
    {
        game().knowledge = a_little_knowledge();
        riddler->npc.know_area = RIDDLER_FIRST + area;
    }
    /* the riddler asks his nth riddle; what is heard */
    std::string asks(int nth)
    {
        for (unsigned seed = 1;; seed++) {
            srandom(seed);
            if (RANDOM((int)game().knowledge.riddlers[riddler->npc.know_area - RIDDLER_FIRST].riddles.size()) == nth) {
                srandom(seed);
                break;
            }
        }
        game().riddles.pose(riddler, ann.c);
        return all_told(ann.ear);
    }
    /* whether it is the answer; what the riddler says to it is in reply */
    bool right(const std::string &text)
    {
        const bool yes = game().riddles.hear(ann.c, text.c_str());

        reply = all_told(ann.ear);
        return yes;
    }
    std::string reply;
};

} // namespace

TEST_CASE("riddles: each has its solutions, small or capital, anywhere in what is said, and who is right is sent on")
{
    for (int area = 0; area < RIDDLER_COUNT; area++) {
        Riddled r(area);
        const Riddler &knows = game().knowledge.riddlers[area];

        for (int nth = 0; nth < (int)knows.riddles.size(); nth++) {
            std::string question =
                    "Riddler: \"Here is a riddle. You have 3 minutes and 3 attempts to say the correct answer.\n\"\n";
            for (const std::string &line : knows.riddles[(size_t)nth].lines) {
                question += "Riddler: \"" + line + "\"\n";
            }
            for (const std::string &word : knows.riddles[(size_t)nth].solutions) {
                INFO("riddler ", area, ", riddle ", nth, ", solution ", word);
                std::string shouted = word;
                std::transform(word.begin(), word.end(), shouted.begin(), toupper);
                for (const std::string &said : {"I say: " + word + "!", shouted}) {
                    r.ann.c.transfer_to(ARENA_X, ARENA_Y);
                    CHECK(r.asks(nth) == question);
                    CHECK(r.ann.c->player.riddler == r.riddler.nr());
                    CHECK_FALSE(r.right("is it a teapot, or " + word + "ish?"));
                    CHECK(r.right(said));
                    CHECK(has(r.reply, "That's absolutely correct, Ann!"));
                    CHECK(r.ann.c->player.riddler == 0);
                    CHECK_FALSE(game().riddles.guesser(r.riddler));
                    CHECK(std::abs(r.ann.c->x - knows.x) + std::abs(r.ann.c->y - knows.y) == 0);
                }
            }
        }
    }
}

TEST_CASE("riddles: the answer is simply said aloud")
{
    Riddled r(0);
    const Riddler &knows = game().knowledge.riddlers[0];

    r.asks(0);
    std::string answer = knows.riddles[0].solutions[0];
    r.ann.c.say(answer.data());
    CHECK(r.ann.c->player.riddler == 0);
    CHECK(r.ann.c->x == knows.x);
    CHECK(r.ann.c->y == knows.y);
}

TEST_CASE("riddles: a riddler without any says so and asks nobody")
{
    Riddled r(2);

    game().knowledge.riddlers[2].riddles.clear();
    game().riddles.pose(r.riddler, r.ann.c);
    CHECK(has(all_told(r.ann.ear), "I know no riddle."));
    CHECK(r.ann.c->player.riddler == 0);
    CHECK_FALSE(game().riddles.guesser(r.riddler));
}

TEST_CASE("riddles: three attempts, then one starts over")
{
    Riddled r(0);

    r.asks(ICE);
    CHECK_FALSE(r.right("fire"));
    CHECK(has(r.reply, "Sorry, that's not right. You have 2 more attempts!"));
    CHECK_FALSE(r.right("")); /* saying nothing counts too */
    CHECK(has(r.reply, "Sorry, that's not right. You have 1 more attempt!"));
    CHECK_FALSE(r.right("water"));
    CHECK(has(r.reply, "Now you'll have to bring me the book again to start over!"));
    CHECK(r.ann.c->player.riddler == 0);
    CHECK_FALSE(game().riddles.guesser(r.riddler));
    CHECK_FALSE(r.right("ice"));
    CHECK(r.reply.empty());
}

TEST_CASE("riddles: when the time is up the one who was asked hears so, and may no longer answer")
{
    Riddled r(1);

    r.asks(ECHO);
    for (int n = 1; n < RIDDLE_TIMEOUT; n++) {
        game().riddles.count_down(r.riddler);
    }
    CHECK_FALSE(has(all_told(r.ann.ear), "Too late!"));
    CHECK(game().riddles.guesser(r.riddler) == r.ann.c);
    game().riddles.count_down(r.riddler);
    CHECK(has(all_told(r.ann.ear), "Riddler tells you: Too late!"));
    CHECK(r.ann.c->player.riddler == 0);
    CHECK_FALSE(game().riddles.guesser(r.riddler));
}

TEST_CASE("riddles: only the one who was asked may answer, a player, to a riddler who remembers him")
{
    const struct {
        const char *what;
        void (*change)(Riddled &r);
        bool forgets; /* the player no longer has a riddle */
    } rows[] = {{"not a player", [](Riddled &r) { r.ann.c->flags &= ~(unsigned long long)CF_PLAYER; }, false},
                {"never asked", [](Riddled &r) { r.ann.c->player.riddler = 0; }, true},
                {"asked by a player", [](Riddled &r) { r.riddler->flags |= CF_PLAYER; }, true},
                {"asked by no riddler", [](Riddled &r) { r.riddler->npc.know_area = RIDDLER_FIRST - 1; }, true},
                {"nor by this one", [](Riddled &r) { r.riddler->npc.know_area = RIDDLER_FIRST + RIDDLER_COUNT; }, true},
                {"somebody else is asked now",
                 [](Riddled &r) {
                     game().riddles.pose(r.riddler, make_player({.name = "Bob", .x = ARENA_X + 4}));
                     all_told(r.ann.ear);
                 },
                 true}};

    for (const auto &row : rows) {
        INFO("row: ", row.what);
        Riddled r(0);
        r.asks(ICE);
        row.change(r);
        CHECK_FALSE(r.right("ice"));
        CHECK(r.reply.empty());
        CHECK((r.ann.c->player.riddler == 0) == row.forgets);
    }
    Riddled r(0);
    r.asks(ICE);
    r.ann.c.transfer_to(ARENA_X + 100, ARENA_Y); /* out of his sight: not heard, and not held against him */
    CHECK_FALSE(r.right("ice"));
    CHECK(r.ann.c->player.riddler == r.riddler.nr());
    r.ann.c.transfer_to(ARENA_X, ARENA_Y);
    CHECK(r.right("ice"));
}

TEST_CASE("riddles: with no room where he would be sent the one who is right stays and may answer again")
{
    Riddled r(0);

    const Riddler &knows = game().knowledge.riddlers[0];

    for (int y = knows.y - 10; y <= knows.y + 10; y++) {
        for (int x = knows.x - 10; x <= knows.x + 10; x++) {
            Tile::at(x, y)->flags = MF_MOVEBLOCK;
        }
    }
    r.asks(ICE);
    CHECK(r.right("ice"));
    CHECK(has(r.reply, "Oops! Something went wrong. Please try again a bit later."));
    CHECK(r.ann.c->player.riddler == r.riddler.nr());
}

TEST_CASE("riddles: a word of forty letters or more is no answer, and the rest of it is a word of its own (legacy)")
{
    Riddled r(0);

    r.asks(ICE);
    CHECK_FALSE(r.right(std::string(40, 'x')));
    CHECK(r.right(std::string(40, 'x') + "ice"));
}

/* ---- the banks of switches ---- */

namespace {

/* where each bank's six switches stand, one below the other from x, y, and its door */
const struct {
    int x, y, temp, doorx, doory;
} banks[SWITCH_ROWS] = {{23, 707, 1047, 23, 720},
                        {23, 727, 1069, 23, 741},
                        {23, 747, 1076, 23, 761},
                        {23, 767, 1084, 31, 781},
                        {23, 787, 1088, 19, 803}};
constexpr int DOOR_TEMPLATE = 1200;

struct Lab {
    BlankWorld w;
    Speaker ann{{.name = "Ann"}};
    Item doors[SWITCH_ROWS], switches[SWITCH_ROWS][SWITCHES_IN_ROW];

    Lab()
    {
        define_item_template(DOOR_TEMPLATE,
                             {.name = "door", .flags = IF_USE | IF_MOVEBLOCK | IF_SIGHTBLOCK, .driver = IDR_LAB9DOOR});
        for (int b = 0; b < SWITCH_ROWS; b++) {
            define_item_template(banks[b].temp, {.name = "switch", .flags = IF_USE, .driver = IDR_LAB9SWITCH});
            for (int n = 0; n < SWITCHES_IN_ROW; n++) {
                switches[b][n] = put(banks[b].temp, banks[b].x, banks[b].y + n);
                Lab9SwitchData(switches[b][n]).set_bank(b + 1);
            }
            doors[b] = put(DOOR_TEMPLATE, banks[b].doorx, banks[b].doory);
            Lab9DoorData(doors[b]).set_bank(b + 1);
            doors[b]->duration = 77;
        }
        game().knowledge = a_little_knowledge();
        srandom(9);
        game().riddles.init();
        settle();
    }
    /* what the item ticker does after the game shut a door (item_tick.cpp) */
    void settle()
    {
        for (Item door : doors) {
            door->active = 0;
        }
    }
    static Item put(int temp, int x, int y)
    {
        Item it = Item::create(temp);

        it->x = (short)x;
        it->y = (short)y;
        Tile::at(x, y)->it = (unsigned)it.nr();
        return it;
    }
    static bool open(Item door)
    {
        const bool open = door->active != 0;

        CHECK(((door->flags & IF_MOVEBLOCK) == 0) == open);
        CHECK(((door->flags & IF_SIGHTBLOCK) == 0) == open);
        CHECK((Lab9DoorData(door).closed() == 0) == open);
        return open;
    }
    /* what the note at a switch says */
    std::string note(int b, int n) const
    {
        const std::string text = switches[b][n]->description, start = "a note that reads: ";
        const size_t at = text.find(start);

        REQUIRE(at != std::string::npos);
        return text.substr(at + start.size(), text.size() - at - start.size() - 1);
    }
    std::string flip(int b, int n)
    {
        CHECK(item_kind(IDR_LAB9SWITCH).use(ann.c, switches[b][n]) == 1);
        return all_told(ann.ear);
    }
};

} // namespace

TEST_CASE("switches: at first all are off, each of a bank with another note, and the doors shut")
{
    Lab l;

    for (int b = 0; b < SWITCH_ROWS; b++) {
        INFO("bank ", b + 1);
        std::set<std::string> notes;
        for (int n = 0; n < SWITCHES_IN_ROW; n++) {
            notes.insert(l.note(b, n));
            CHECK(Lab9SwitchData(l.switches[b][n]).state() == 1);
            CHECK(l.switches[b][n]->active == 0u);
        }
        CHECK(notes.size() == SWITCHES_IN_ROW);
        CHECK_FALSE(l.open(l.doors[b]));
    }
}

TEST_CASE("switches: only one setting of a bank opens its door and no other, and what is true stays true")
{
    Lab l;

    for (int b = 0; b < SWITCH_ROWS; b++) {
        std::map<std::string, bool> truth; /* what a bank's notes turned out to be */
        for (int time = 0; time < 12; time++) {
            INFO("bank ", b + 1, ", time ", time);
            if (time) {
                game().riddles.reset_bank(b + 1, true);
                l.settle();
            }
            int opened = 0;
            bool was_open = false;
            /* every setting, one switch at a time (Gray code), and back to the first */
            for (int k = 1; k <= 64; k++) {
                const std::string told = l.flip(b, k < 64 ? __builtin_ctz(k) : SWITCHES_IN_ROW - 1);
                const bool open = l.open(l.doors[b]);

                CHECK(has(told, "You hear a door open nearby.") == open);
                CHECK((l.doors[b]->active == 77u) == open);
                CHECK(!(open && was_open));
                was_open = open;
                opened += open;
                for (int n = 0; open && n < SWITCHES_IN_ROW; n++) {
                    const bool on = Lab9SwitchData(l.switches[b][n]).state() == 0;
                    const auto [known, is_new] = truth.insert({l.note(b, n), on});
                    INFO(l.note(b, n));
                    CHECK(known->second == on);
                }
                for (int other = 0; other < SWITCH_ROWS; other++) {
                    if (other != b && open) {
                        CHECK_FALSE(l.open(l.doors[other]));
                    }
                }
            }
            CHECK(opened == 1);
        }
        CHECK(truth.size() == game().knowledge.notes[b].size()); /* each of them is drawn some time */
        for (const SwitchNote &note : game().knowledge.notes[b]) {
            INFO(note.text);
            CHECK(truth[note.text] == note.is_true);
        }
    }
}

TEST_CASE("switches: with a switch or the door missing nothing opens, and it is complained about")
{
    Lab l;
    auto complains = [&](const char *what) {
        bool opened = true;
        const std::string log = logged([&] { opened = game().riddles.check_door(1); });

        return !opened && has(log, what);
    };

    Tile::at(banks[0].doorx, banks[0].doory)->it = 0;
    CHECK(complains("no door at"));
    Tile::at(banks[0].x, banks[0].y + 2)->it = 0;
    CHECK(complains("no switch at"));
    CHECK(has(logged([] { game().riddles.reset_bank(1, false); }), "no switch at"));
    Tile::at(banks[0].x, banks[0].y + 2)->it = (unsigned)l.doors[1].nr(); /* something else in its place */
    CHECK(complains("no switch at"));
    for (int bank : {0, SWITCH_ROWS + 1}) {
        INFO("bank ", bank);
        bool open = true;
        CHECK(has(logged([&] { open = game().riddles.check_door(bank); }), "bad bank number"));
        CHECK_FALSE(open);
        CHECK(has(logged([&] { game().riddles.reset_bank(bank, true); }), "bad bank number"));
    }
}

TEST_CASE("switches: a lamp beside the door shines as before when it has opened and shut again")
{
    Lab l;
    Item door = l.doors[0];
    const auto light = [&] {
        std::vector<int> out;

        for (int y = door->y - LIGHTDIST; y <= door->y + LIGHTDIST; y++) {
            for (int x = door->x - LIGHTDIST; x <= door->x + LIGHTDIST; x++) {
                out.push_back(Tile::at(x, y)->light);
            }
        }
        return out;
    };

    for (int y = door->y - LIGHTDIST; y <= door->y + LIGHTDIST; y++) { /* a wall, the door in it */
        if (y != door->y) {
            Tile::at(door->x, y)->flags |= MF_SIGHTBLOCK;
        }
    }
    l.ann.c.transfer_to(door->x - 2, door->y);
    l.ann.c->light = 100;
    game().map.add_light(l.ann.c->x, l.ann.c->y, 100);
    const std::vector<int> before = light();

    for (int k = 1; k <= 64 && !l.open(door); k++) { /* every setting of the switches: one of them opens it */
        l.flip(0, k < 64 ? __builtin_ctz(k) : SWITCHES_IN_ROW - 1);
    }
    REQUIRE(l.open(door));
    CHECK(light() != before); /* it shines through */
    l.flip(0, 0);
    REQUIRE_FALSE(l.open(door));
    CHECK(light() == before);
}

/* ---- the doors ---- */

TEST_CASE("lab doors: from the left or below they open, from the right or above only if they are open already")
{
    const struct {
        int dx, dy;
        bool opens;
    } rows[] = {{-1, 0, true}, {0, 1, true}, {1, 0, false}, {0, -1, false}};

    for (const auto &r : rows) {
        INFO("from ", r.dx, ",", r.dy);
        Lab l;
        Item door = l.doors[0];
        l.ann.c.transfer_to(door->x + r.dx, door->y + r.dy);
        REQUIRE(l.ann.c->x == door->x + r.dx);
        REQUIRE(l.ann.c->y == door->y + r.dy);
        all_told(l.ann.ear);
        const std::string before = l.note(0, 0) + l.note(0, 1) + l.note(0, 2) + l.note(0, 3);

        CHECK(item_kind(IDR_LAB9DOOR).use(l.ann.c, door) == (r.opens ? 1 : 0));
        CHECK(has(all_told(l.ann.ear), "It's locked and no key will open it.") == !r.opens);
        CHECK(((door->flags & IF_MOVEBLOCK) == 0) == r.opens);
        CHECK((Lab9DoorData(door).closed() == 0) == r.opens);
        CHECK(l.note(0, 0) + l.note(0, 1) + l.note(0, 2) + l.note(0, 3) == before);

        door->active = 77; /* as Item::use() leaves an open one */
        CHECK(item_kind(IDR_LAB9DOOR).use(l.ann.c, door) == 1);
        CHECK((door->flags & IF_MOVEBLOCK) != 0u);
        CHECK((door->flags & IF_SIGHTBLOCK) != 0u);
        CHECK(Lab9DoorData(door).closed() == 1);
        CHECK(l.note(0, 0) + l.note(0, 1) + l.note(0, 2) + l.note(0, 3) != before); /* and the bank asks anew */
    }
}

TEST_CASE("lab doors: the game itself shuts one, open or not, but not on somebody standing in it")
{
    Lab l;
    Item door = l.doors[0];

    door->flags &= ~(unsigned long long)(IF_MOVEBLOCK | IF_SIGHTBLOCK);
    l.ann.c.transfer_to(door->x, door->y);
    REQUIRE(l.ann.c->x == door->x);
    CHECK(item_kind(IDR_LAB9DOOR).use(Character(), door) == 0);
    CHECK((door->flags & IF_MOVEBLOCK) == 0u);
    l.ann.c.transfer_to(ARENA_X, ARENA_Y);
    CHECK(item_kind(IDR_LAB9DOOR).use(Character(), door) == 1);
    CHECK((door->flags & IF_MOVEBLOCK) != 0u);
    CHECK((door->flags & IF_SIGHTBLOCK) != 0u);
}

TEST_CASE("switches: without notes for a row its switches stay as they are and its door shut, and the log says why")
{
    Lab l;

    game().knowledge.notes[1].clear();
    CHECK(has(logged([] { game().riddles.reset_bank(2, true); }), "no notes for the switches of row 2"));
    CHECK_FALSE(game().riddles.check_door(2));
    CHECK_FALSE(l.open(l.doors[1]));
}
