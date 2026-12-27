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
 * The pentagram quest and the Black Stronghold's blood pentagram
 * (items/kinds/pentagram.cpp, items/item_pentagram.cpp), on a blank world:
 * who may activate which, what the top five are worth, when the quest is
 * solved, and what each pentagram calls up.
 */
#include "testutil.h"

#include <set>
#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/items/item_pentagram.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

struct Seeker {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Seeker(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    std::string heard()
    {
        return all_told(ear);
    }
};

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

/* a pentagram of this value and level, somewhere of its own on the map */
Item make_pentagram(int number, int level, int k)
{
    Item it = make_item(
            {.name = "pentagram", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_PENTAGRAM, .x = 20 + k, .y = 20});

    PentagramData(it).set_number(number);
    PentagramData(it).set_level(level);
    return it;
}

/* the creatures the pentagrams call up: every template they can name */
void define_guards()
{
    for (int n = 0; n < 23; n++) {
        define_char_template(CT_PENTA1ST + n, {.name = "Penta"});
    }
    for (int n = 0; n < 5; n++) {
        define_char_template(CT_PENTAICE1ST + n, {.name = "Ice"});
    }
    for (int n = 0; n < 4; n++) {
        define_char_template(CT_PENTATOP1ST + n, {.name = "Top"});
    }
    define_item_template(IT_SOULSTONE, {.name = "Soulstone", .flags = IF_TAKE});
}

} // namespace

TEST_CASE("pentagrams: one that is already on tells the user so")
{
    BlankWorld w;
    Seeker s;
    Item p = make_pentagram(3, 0, 0);

    p->active = 100;
    CHECK(use(s.c, p) == 0);
    CHECK(has(s.heard(), "This pentagram is already active."));
}

TEST_CASE("pentagrams: the rank allowed rises with the level, and a higher rank is told the one it is reserved for")
{
    struct Row {
        int level, reserved; /* the pentagram is for this rank and below */
    };
    const Row rows[] = {{0, 5}, {4, 9}, {5, 11}, {6, 12}, {7, 14}, {8, 15}, {9, 17}, {10, 18}, {11, 20}, {14, 23}};

    for (const Row &r : rows) {
        BlankWorld w;
        Seeker s;
        Item p = make_pentagram(3, r.level, 0);

        INFO(r.level);
        s.c->points_tot = 0;
        while (s.c.rank() <= r.reserved && s.c->points_tot < 2000000000) {
            s.c->points_tot += 1000;
            if (s.c->points_tot > 100000000) {
                s.c->points_tot += 10000000;
            }
        }
        if (s.c.rank() <= r.reserved) {
            continue; /* the highest rank cannot be above it */
        }
        CHECK(use(s.c, p) == 0);
        const std::string text = s.heard();

        CHECK(has(text, "You cannot use this pentagram. It is reserved for rank "));
        CHECK(has(text, rank_name[min(23, max(0, r.reserved))]));
        CHECK(p->active == 0u);
    }
}

TEST_CASE("pentagrams: activating one tells its worth and the top five of the activator, and keeps their sum as bonus")
{
    BlankWorld w;
    define_guards();
    Seeker s;
    /* seven pentagrams of his: the values go in every place of the top five */
    const int values[] = {5, 9, 3, 7, 1, 2, 4};
    Item last;

    for (int k = 0; k < 7; k++) {
        Item p = make_pentagram(values[k], 0, k);

        PentagramData(p).set_activator(s.c.nr());
        p->active = (unsigned)-1; /* on, as an activated one is */
        last = p;
    }
    Item mine = make_pentagram(6, 0, 8);

    CHECK(use(s.c, mine) == 1);
    CHECK(PentagramData(mine).activator() == (unsigned)s.c.nr());
    CHECK(mine->duration == (unsigned)-1);
    const std::string text = s.heard();

    CHECK(has(text, "You activated the pentagram with the value 6. It is worth 6 experience points."));
    CHECK(has(text, "You're holding:"));
    /* the highest five of 9 7 6 5 4 (3 2 1 are below), each worth v*v/7+1 */
    CHECK(has(text, "Pentagram   9, worth    12 points."));
    CHECK(has(text, "Pentagram   7, worth     8 points."));
    CHECK(has(text, "Pentagram   6, worth     6 points."));
    CHECK(has(text, "Pentagram   5, worth     4 points."));
    CHECK(has(text, "Pentagram   4, worth     3 points."));
    CHECK_FALSE(has(text, "Pentagram   3,"));
    const int exp = 12 + 8 + 6 + 4 + 3;

    CHECK(s.c->player.pent_exp == exp);
    CHECK(has(text, "total of 33 experience points."));
    CHECK(has(text, "There are 8 pentagrammas total, of which 8 are active."));
}

TEST_CASE("pentagrams: a pentagram of value one is worth one experience point, singular")
{
    BlankWorld w;
    define_guards();
    Seeker s;
    Item p = make_pentagram(1, 0, 0);

    CHECK(use(s.c, p) == 1);
    const std::string text = s.heard();

    CHECK(has(text, "with the value 1. It is worth 1 experience point."));
    CHECK(has(text, "Pentagram   1, worth     1 point."));
}

TEST_CASE("pentagrams: pentagrams others have switched on are not counted among the user's, only among the active")
{
    BlankWorld w;
    define_guards();
    Seeker s;
    Character other = make_player({.name = "Other", .x = ARENA_X + 5});
    Item theirs = make_pentagram(8, 0, 0);
    Item off = make_pentagram(8, 0, 1);

    PentagramData(theirs).set_activator(other.nr());
    theirs->active = (unsigned)-1;
    PentagramData(off).set_activator(s.c.nr()); /* his, but not on: not counted */
    Item mine = make_pentagram(2, 0, 2);

    CHECK(use(s.c, mine) == 1);
    const std::string text = s.heard();

    CHECK(has(text, "Pentagram   2, worth     1 point.")); /* the worth counts, not the number */
    CHECK_FALSE(has(text, "Pentagram   8"));
    CHECK(has(text, "There are 3 pentagrammas total, of which 2 are active."));
}

TEST_CASE("pentagrams: activating one calls up its three guards, and again replaces only the missing ones")
{
    BlankWorld w;
    define_guards();
    Seeker s;
    Item p = make_pentagram(1, 4, 0);

    CHECK(use(s.c, p) == 1);
    for (int m = 1; m < 4; m++) {
        REQUIRE(p->data[m] != 0u);
        CHECK(Character(p->data[m])->npc_state.spawned_by == p.nr());
    }
    const unsigned first = p->data[1], second = p->data[2];

    Character(p->data[3])->flags |= CF_BODY; /* a dead guard is replaced */
    p->active = 0;
    CHECK(use(s.c, p) == 1);
    CHECK(p->data[1] == first);
    CHECK(p->data[2] == second);
    CHECK(p->data[3] != 0u);
    CHECK_FALSE(Character(p->data[3]).is_body());
}

TEST_CASE("pentagrams: a switched-on one that the ticker uses fills the empty guard places and says nothing")
{
    BlankWorld w;
    define_guards();
    Item p = make_pentagram(1, 4, 0);

    p->active = 50;
    CHECK(item_kind(IDR_PENTAGRAM).use(Character(), p) == 0);
    for (int m = 1; m < 4; m++) {
        CHECK(p->data[m] != 0u);
    }
}

TEST_CASE("pentagrams: the one that brings the number of active ones to what the quest needs solves it for all")
{
    BlankWorld w;
    define_guards();
    Seeker s({.name = "Solver"});
    Character other = make_player({.name = "Other", .x = ARENA_X + 5});
    Listener other_ear(MAXPLAYER - 2);

    other_ear.attach(other.nr());
    told(other_ear);
    const int needed = game().pentagrams.needed();

    for (int k = 0; k < needed - 1; k++) {
        Item p = make_pentagram(1, 0, k);

        PentagramData(p).set_activator(s.c.nr());
        p->active = (unsigned)-1;
    }
    other->player.pent_exp = 50;
    Item last = make_pentagram(7, 0, needed);
    const unsigned exp_before = other->points_tot;

    CHECK(use(s.c, last) == 0); /* solving returns 0: nothing more to do with this one */
    const std::string text = s.heard();
    const int bonus = 7 * 7 * 3 / 7 + 1;

    CHECK(has(text, "You solved the pentagram quest. Congratulations!"));
    CHECK(has(text, ("You will get " + std::to_string(bonus) + " bonus experience points.").c_str()));
    CHECK(has(all_told(other_ear), "Solver solved the pentagram quest!"));
    /* everyone online is paid his bonus and it is cleared */
    CHECK(other->points_tot > exp_before);
    CHECK(other->player.pent_exp == 0);
    CHECK(s.c->player.pent_exp == 0);
    /* every pentagram goes dark for ten to thirty seconds, and a new round is set */
    for (Item it : Item::all()) {
        if (it->driver == IDR_PENTAGRAM) {
            CHECK(it->active >= (unsigned)(TICKS * 10));
            CHECK(it->active < (unsigned)(TICKS * 30));
            CHECK(it->duration == it->active);
        }
    }
}

TEST_CASE("pentagram guards: the level sets which creature template is called up, with a little spread")
{
    struct Row {
        int level;
        std::set<int> temps;
    };
    const Row rows[] = {
            {0, {CT_PENTA1ST + 0, CT_PENTA1ST + 1}}, /* one below 0 is 0 */
            {6, {CT_PENTA1ST + 5, CT_PENTA1ST + 6, CT_PENTA1ST + 7}},
            {10, {CT_PENTA1ST + 9, CT_PENTA1ST + 10}},
            {11, {CT_PENTA1ST + 11, CT_PENTA1ST + 12}},
            {17, {CT_PENTA1ST + 17, CT_PENTAICE1ST + 1}},
            {18, {CT_PENTAICE1ST + 1, CT_PENTAICE1ST + 2}},
            {21, {CT_PENTATOP1ST + 0}},
            {22, {CT_PENTATOP1ST + 1}},
            {23, {CT_PENTATOP1ST + 2}},
            {30, {CT_PENTATOP1ST + 3}},
    };

    for (const Row &r : rows) {
        BlankWorld w;

        define_guards();
        Item p = make_pentagram(1, r.level, 0);
        std::set<int> seen;

        INFO(r.level);
        for (int n = 0; n < 40; n++) {
            const Character guard = spawn_penta_enemy(p);

            REQUIRE(guard);
            CHECK(r.temps.count(guard->temp) == 1);
            seen.insert(guard->temp);
            guard->used = USE_EMPTY;
            Tile::at(guard->x, guard->y)->ch = 0;
        }
        CHECK(seen.size() == r.temps.size());
    }
}

TEST_CASE("pentagram guards: each is bound to its pentagram and wanders near it, and a few are made strong")
{
    BlankWorld w;
    define_guards();
    for (int n = 0; n < 23; n++) {
        define_char_template(CT_PENTA1ST + n, {.name = "Penta", .attrib = 40, .skill = 5});
        CharTemplate(CT_PENTA1ST + n)->flags |= CF_RESPAWN; /* the pentagram calls a new one, he does not come back */
    }
    Item p = make_pentagram(1, 4, 0);
    int strong = 0, normal = 0, most = 0;

    for (int n = 0; n < 200; n++) {
        const Character g = spawn_penta_enemy(p);

        REQUIRE(g);

        CHECK_FALSE(g.has(CF_RESPAWN));
        CHECK(g->npc_state.spawned_by == p.nr());
        CHECK(g->npc.rest_pos == XY2M(p->x, p->y));
        CHECK(g->npc.random_walk == minutes(2));
        CHECK(g->npc.random_walk_distance == 8);
        CHECK(g->dir == 1);
        if (std::string(g->name).rfind("Strong ", 0) == 0) {
            strong++;
            bool soulstone = false;

            for (auto [slot, it] : g.inventory()) {
                soulstone = soulstone || it->driver == IDR_SOULSTONE;
            }
            CHECK(soulstone);
            CHECK(std::string(g->reference) == g->name);
            for (const auto &attrib : g->attrib) { /* up to a fifth more */
                CHECK(attrib[ST_BARE] >= 40);
                CHECK(attrib[ST_BARE] < 40 + 40 / 5);
                most = max(most, attrib[ST_BARE]);
            }
            CHECK(g->skill[SK_REST][ST_BARE] == 5); /* what is this small stays */
        } else {
            normal++;
            CHECK(g->attrib[0][ST_BARE] == 40);
        }
        g->used = USE_EMPTY;
        Tile::at(g->x, g->y)->ch = 0;
    }
    CHECK(strong > 0);
    CHECK(most > 40);
    CHECK(normal > strong); /* about one in twenty-five */
}

TEST_CASE("pentagram guards: a guard that cannot be placed is thrown away")
{
    BlankWorld w;
    define_guards();
    Item p = make_pentagram(1, 4, 0);

    for (int y = 0; y < MAPY; y++) { /* nowhere to stand */
        for (int x = 15; x < 26; x++) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
    }
    CHECK_FALSE(spawn_penta_enemy(p));
    for (Character c : Character::all()) {
        CHECK(c->used != USE_ACTIVE);
    }
}

TEST_CASE("the pentagram ticker: now and then an idle pentagram calls up a guard for its first empty place; a "
          "switched-on one does not")
{
    BlankWorld w;
    define_guards();
    Item p = make_pentagram(1, 4, 0);
    int filled = 0;

    for (int n = 0; n < 400 && p->data[1] == 0; n++) {
        ::pentagram(p);
    }
    filled = p->data[1] != 0u;
    CHECK(filled);
    CHECK(p->data[2] == 0u); /* one at a time */
    p->active = 10;
    Item q = make_pentagram(1, 4, 1);

    q->active = 10;
    for (int n = 0; n < 400; n++) {
        ::pentagram(q);
    }
    CHECK(q->data[1] == 0u);
}

TEST_CASE("pentagram guards: a guard of its own that is in none of the slots is reported, those in a slot are not")
{
    BlankWorld w;
    define_guards();
    Item p = make_pentagram(1, 4, 0);
    Character kept = make_npc({.name = "Kept", .x = ARENA_X + 5});
    Character lost = make_npc({.name = "Lost", .x = ARENA_X + 6});

    Character dweller = make_npc({.name = "Dweller", .x = ARENA_X + 7});

    kept->npc_state.spawned_by = p.nr();
    lost->npc_state.spawned_by = p.nr();
    kept->npc.rest_pos = lost->npc.rest_pos = XY2M(p->x, p->y); /* as post_guard() leaves them */
    dweller->npc_state.spawned_by = p.nr(); /* the strength of one in the Random Dungeon: the same number by chance */
    p->data[1] = (unsigned)kept.nr();
    const std::string log = logged([&] { report_lost_guards(p); });

    CHECK(has(log, "lost guard: Lost (" + num(lost)));
    CHECK_FALSE(has(log, "lost guard: Kept"));
    CHECK_FALSE(has(log, "lost guard: Dweller"));
    /* it only logs: neither is changed */
    CHECK(kept->used == USE_ACTIVE);
    CHECK(lost->used == USE_ACTIVE);
}

TEST_CASE("blood pentagrams: wiping starts the blood coming back, a step of its sprite each time it expires, then it "
          "is clean again")
{
    BlankWorld w;
    Seeker s;
    Item p = make_item({.name = "blood", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_BLOODPENTA, .x = 20, .y = 20});

    for (int place = 1; place <= 8; place++) {
        game().sprites.add(5000 - place, "things/blood." + std::to_string(place)); /* the numbers are in no order */
    }
    p->sprite[0] = 4999;
    CHECK(use(s.c, p) == 1);
    CHECK(has(s.heard(), "You try to wipe off the blood, but it seems to be coming back slowly."));
    CHECK(BloodPentagramData(p).state() == 1u);
    CHECK(p->sprite[0] == 4998);
    for (int step = 2; step <= 7; step++) {
        item_kind(IDR_BLOODPENTA).expire(p);
        CHECK(BloodPentagramData(p).state() == (unsigned)step);
        CHECK(p->sprite[0] == 4999 - step);
    }
    item_kind(IDR_BLOODPENTA).expire(p);
    CHECK(BloodPentagramData(p).state() == 0u);
    CHECK(p->sprite[0] == 4999);
    item_kind(IDR_BLOODPENTA).expire(p); /* clean: nothing changes */
    CHECK(BloodPentagramData(p).state() == 0u);
    CHECK(p->sprite[0] == 4999);
}

TEST_CASE("pentagrams: solving the quest lights only pentagrams, and pays only those somebody plays")
{
    BlankWorld w;
    define_guards();
    Seeker s({.name = "Solver"});
    Character npc = make_npc({.name = "Rat", .x = ARENA_X + 5});
    Character away = make_player({.name = "Away", .x = ARENA_X + 7});
    Item lamp = make_item({.name = "lamp", .x = ARENA_X + 9, .y = ARENA_Y});
    Item dark = make_pentagram(1, 0, 200);
    const int before = Tile::at(220, 20)->light;

    dark->light[1] = 50;
    away->used = USE_NONACTIVE;
    npc->player.pent_exp = away->player.pent_exp = 50;
    Item last = make_pentagram(7, 0, 0);
    CHECK(use(s.c, last) != 0); /* one of the 54 it needs; the lamp is none of them */
    CHECK(has(s.heard(), "Pentagram   7"));
    logged([&] { solved_pentagram(s.c, last); });
    CHECK(npc->points_tot == 0);
    CHECK(npc->player.pent_exp == 50);
    CHECK(away->points_tot == 50); /* he is paid though he is away */
    CHECK(away->player.pent_exp == 0);
    CHECK(lamp->active == 0u);
    CHECK(dark->active != 0u);
    CHECK(Tile::at(220, 20)->light == before + 50);
}

TEST_CASE("pentagrams: the next round needs as many as there are players and three dice of twenty, 54 at the start")
{
    BlankWorld w;
    PentagramQuest quest;

    CHECK(quest.needed() == 54);
    for (int seed = 1; seed <= 50; seed++) {
        srandom(seed);
        int dice = 0;
        for (int n = 0; n < 3; n++) {
            dice += RANDOM(20);
        }
        srandom(seed);
        logged([&] { quest.new_round(7); });
        CHECK(quest.needed() == 7 + dice);
    }
}
