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

#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "core/server.h"
#include "Common/itemdrivers.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/npc/lab9.h"

#include "command_speaker.h"

/* ---- the riddlers ---- */

namespace {

/* the words each riddler takes, riddle by riddle; a / between words that are as good */
const char *const answers[RIDDLEGIVERS] = {
        "alphabet bark broom darkness/dark echo ice promise shadow snowflake/snow future/tomorrow dew",
        "anchor bubble coffin/grave/tomb hole match moon frost memory/memories shoes/shoe wrong pipe",
        "ashes candle eyes/eye footsteps/steps/step icicle/icicles name/names leaves/leaf onion/onions towel "
        "thorn/prick/sliver plow",
        "coals/coal glove/gloves mirror ocean/sea ring river rust silence square water sponge/sponges",
        "fire keyhole knowledge/wisdom nothing secret stairs/stair/steps temper thimble time/eternity waterfall/falls "
        "wind/storm"};

std::vector<std::string> split(const std::string &text, char at)
{
    std::vector<std::string> parts;
    std::istringstream in(text);

    for (std::string part; std::getline(in, part, at);) {
        parts.push_back(part);
    }
    return parts;
}

/* a player before the riddler of an area, 0 for the first */
struct Riddled {
    BlankWorld w;
    Speaker ann{{.name = "Ann"}};
    Character riddler = make_npc({.name = "Riddler", .x = ARENA_X + 2});

    explicit Riddled(int area)
    {
        riddler->npc.know_area = RIDDLE_MIN_AREA + area;
    }
    /* the riddler asks his nth riddle; what is heard */
    std::string asks(int nth)
    {
        for (unsigned seed = 1;; seed++) {
            srandom(seed);
            if (RANDOM(MAX_RIDDLES) == nth) {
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

TEST_CASE("riddles: each has its answers, small or capital, anywhere in what is said, and the right one is sent on")
{
    const struct {
        int x, y;
    } rooms[RIDDLEGIVERS] = {{39, 729}, {40, 749}, {40, 769}, {40, 789}, {34, 806}};

    for (int area = 0; area < RIDDLEGIVERS; area++) {
        Riddled r(area);
        const std::vector<std::string> riddles = split(answers[area], ' ');
        REQUIRE(riddles.size() == MAX_RIDDLES);
        std::set<std::string> questions;

        for (int nth = 0; nth < MAX_RIDDLES; nth++) {
            for (const std::string &word : split(riddles[nth], '/')) {
                INFO("riddler ", area, ", riddle ", nth, ", answer ", word);
                r.ann.c.transfer_to(ARENA_X, ARENA_Y);
                const std::string question = r.asks(nth);
                CHECK(has(question, "Here is a riddle. You have 3 minutes and 3 attempts to say the correct answer."));
                questions.insert(question);
                INFO(question);
                CHECK(question.find('?', question.size() - 6) != std::string::npos); /* it ends in what he asks */
                CHECK_FALSE(has(question, " ist "));
                CHECK(r.ann.c->player.riddler == r.riddler.nr());
                CHECK_FALSE(r.right("is it a teapot, or " + word + "ish?"));
                CHECK(r.right("I say: " + word + "!"));
                CHECK(r.ann.c->player.riddler == 0);
                CHECK_FALSE(game().riddles.guesser(r.riddler));
                CHECK(std::abs(r.ann.c->x - rooms[area].x) + std::abs(r.ann.c->y - rooms[area].y) == 0);
            }
        }
        CHECK(questions.size() == MAX_RIDDLES);
        r.ann.c.transfer_to(ARENA_X, ARENA_Y);
        r.asks(0);
        std::string shouted = riddles[0];
        shouted.resize(std::min(shouted.size(), shouted.find('/')));
        for (char &ch : shouted) {
            ch = (char)toupper(ch);
        }
        CHECK(r.right(shouted));
    }
}

TEST_CASE("riddles: three attempts, then one starts over")
{
    Riddled r(0);

    r.asks(5); /* ice */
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

    r.asks(0);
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
                {"asked by no riddler", [](Riddled &r) { r.riddler->npc.know_area = RIDDLE_MIN_AREA - 1; }, true},
                {"nor by this one", [](Riddled &r) { r.riddler->npc.know_area = RIDDLE_MAX_AREA + 1; }, true},
                {"somebody else is asked now",
                 [](Riddled &r) {
                     game().riddles.pose(r.riddler, make_player({.name = "Bob", .x = ARENA_X + 4}));
                     all_told(r.ann.ear);
                 },
                 true}};

    for (const auto &row : rows) {
        INFO("row: ", row.what);
        Riddled r(0);
        r.asks(5);
        row.change(r);
        CHECK_FALSE(r.right("ice"));
        CHECK(r.reply.empty());
        CHECK((r.ann.c->player.riddler == 0) == row.forgets);
    }
    Riddled r(0);
    r.asks(5);
    r.ann.c.transfer_to(ARENA_X + 100, ARENA_Y); /* out of his sight: not heard, and not held against him */
    CHECK_FALSE(r.right("ice"));
    CHECK(r.ann.c->player.riddler == r.riddler.nr());
    r.ann.c.transfer_to(ARENA_X, ARENA_Y);
    CHECK(r.right("ice"));
}

TEST_CASE("riddles: with no room where he would be sent the one who is right stays and may answer again")
{
    Riddled r(0);

    for (int y = 729 - 10; y <= 729 + 10; y++) {
        for (int x = 39 - 10; x <= 39 + 10; x++) {
            Tile::at(x, y)->flags = MF_MOVEBLOCK;
        }
    }
    r.asks(5);
    CHECK(r.right("ice"));
    CHECK(has(r.reply, "Oops! Something went wrong. Please try again a bit later."));
    CHECK(r.ann.c->player.riddler == r.riddler.nr());
}

TEST_CASE("riddles: a word of forty letters or more is no answer, and the rest of it is a word of its own (legacy)")
{
    Riddled r(0);

    r.asks(5);
    CHECK_FALSE(r.right(std::string(40, 'x')));
    CHECK(r.right(std::string(40, 'x') + "ice"));
}

/* ---- the banks of switches ---- */

namespace {

/* where each bank's six switches stand, one below the other from x, y, and its door */
const struct {
    int x, y, temp, doorx, doory;
} banks[BANKS] = {{23, 707, 1047, 23, 720},
                  {23, 727, 1069, 23, 741},
                  {23, 747, 1076, 23, 761},
                  {23, 767, 1084, 31, 781},
                  {23, 787, 1088, 19, 803}};
constexpr int DOOR_TEMPLATE = 1200;

struct Lab {
    BlankWorld w;
    Speaker ann{{.name = "Ann"}};
    Item doors[BANKS], switches[BANKS][SWITCHES];

    Lab()
    {
        define_item_template(DOOR_TEMPLATE,
                             {.name = "door", .flags = IF_USE | IF_MOVEBLOCK | IF_SIGHTBLOCK, .driver = IDR_LAB9DOOR});
        for (int b = 0; b < BANKS; b++) {
            define_item_template(banks[b].temp, {.name = "switch", .flags = IF_USE, .driver = IDR_LAB9SWITCH});
            for (int n = 0; n < SWITCHES; n++) {
                switches[b][n] = put(banks[b].temp, banks[b].x, banks[b].y + n);
                Lab9SwitchData(switches[b][n]).set_bank(b + 1);
            }
            doors[b] = put(DOOR_TEMPLATE, banks[b].doorx, banks[b].doory);
            Lab9DoorData(doors[b]).set_bank(b + 1);
            doors[b]->duration = 77;
        }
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

    for (int b = 0; b < BANKS; b++) {
        INFO("bank ", b + 1);
        std::set<std::string> notes;
        for (int n = 0; n < SWITCHES; n++) {
            notes.insert(l.note(b, n));
            CHECK(Lab9SwitchData(l.switches[b][n]).state() == 1);
            CHECK(l.switches[b][n]->active == 0u);
        }
        CHECK(notes.size() == SWITCHES);
        CHECK_FALSE(l.open(l.doors[b]));
    }
}

TEST_CASE("switches: only one setting of a bank opens its door and no other, and what is true stays true")
{
    Lab l;

    for (int b = 0; b < BANKS; b++) {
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
                const std::string told = l.flip(b, k < 64 ? __builtin_ctz(k) : SWITCHES - 1);
                const bool open = l.open(l.doors[b]);

                CHECK(has(told, "You hear a door open nearby.") == open);
                CHECK((l.doors[b]->active == 77u) == open);
                CHECK(!(open && was_open));
                was_open = open;
                opened += open;
                for (int n = 0; open && n < SWITCHES; n++) {
                    const bool on = Lab9SwitchData(l.switches[b][n]).state() == 0;
                    const auto [known, is_new] = truth.insert({l.note(b, n), on});
                    INFO(l.note(b, n));
                    CHECK(known->second == on);
                }
                for (int other = 0; other < BANKS; other++) {
                    if (other != b && open) {
                        CHECK_FALSE(l.open(l.doors[other]));
                    }
                }
            }
            CHECK(opened == 1);
        }
        CHECK(truth.size() == BANK_QUESTIONS);
        if (b == 0) {
            CHECK(truth["Jefferson gives the quest for repair."]);
            CHECK_FALSE(truth["Gunthar lives in Rose Street."]);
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
    for (int bank : {0, BANKS + 1}) {
        INFO("bank ", bank);
        bool open = true;
        CHECK(has(logged([&] { open = game().riddles.check_door(bank); }), "bad bank number"));
        CHECK_FALSE(open);
        CHECK(has(logged([&] { game().riddles.reset_bank(bank, true); }), "bad bank number"));
    }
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
