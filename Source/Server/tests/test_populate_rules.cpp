/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The world jobs (game/world/populate.cpp) and the time of day
 * (global_tick.cpp): the bonus items and the rainbow belt a spawned NPC may
 * carry, resetting character and item templates, the per-minute reset of
 * the tick, reset-all, wipe, remove and populate, the players' skills and
 * the map's lights; the time of day, the moon and the year, and the daily
 * jobs (rent, the unique-item luck rule). The cases about the shipped
 * classes are in the content suite; every other case builds its world.
 */
#include "Common/placed_item.h"
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <vector>

#include "core/server.h"
#include "core/effects.h"
#include "Common/itemdrivers.h"
#include "core/ranks.h"
#include "Common/raise_cost.h"
#include "core/helper.h"
#include "app/game.h"
#include "game/effects/effect_kind.h"
#include "game/items/item_data.h"
#include "game/npc/driver.h"
#include "game/world/calendar.h"
#include "game/characters/depot.h"
#include "game/world/populator.h"
#include "game/world/global_tick.h"

#include "fixture.h"
#include "world_rules.h"

namespace {

/* item templates the code under test makes by number: plain things */
void define_items(std::initializer_list<int> numbers)
{
    for (int n : numbers) {
        define_item_template(n, {.name = "bonus"});
    }
}

/* every item template number a bonus item can be */
const int bonus_numbers[] = {18, 46, 101, 273, 280, 281, 282, 361};

/* the templates a bonus item for each band of experience can be made from: the usual ones, then the rarer ones */
struct Band {
    int points_above; /* the band starts above this many points */
    std::set<int> usual, rare;
};

const Band bands[] = {
        {20000, {273}, {273, 282, 361}}, {500, {101}, {101, 281, 361}}, {-1, {18, 46}, {18, 46, 280, 282}}};

void set_treasures()
{
    for (const Band &b : bands) {
        game().tables.treasures.push_back(
                {b.points_above, {b.usual.begin(), b.usual.end()}, {b.rare.begin(), b.rare.end()}});
    }
}

std::set<int> bonus_templates(int points, int rolls, int *usual_count = nullptr)
{
    static int row = 0; /* each carrier on a tile of its own */
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y + 2 * row++});
    std::set<int> seen;
    int usual = 0;
    const Band *band = nullptr;

    for (const Band &b : bands) {
        if (points > b.points_above) {
            band = &b;
            break;
        }
    }
    for (int n = 0; n < rolls; n++) {
        c->points_tot = points;
        Item it = game().populator.bonus_item(c);

        if (!it) {
            continue;
        }
        seen.insert(it->temp);
        usual += band->usual.count(it->temp) != 0;
        it->used = USE_EMPTY;
    }
    if (usual_count) {
        *usual_count = usual;
    }
    return seen;
}

} // namespace

TEST_CASE(
        "bonus items: the better the carrier, the better the things it may carry, from the first point above each step")
{
    BlankWorld w;

    set_treasures();
    srandom(11);
    for (int n : bonus_numbers) {
        define_items({n});
    }
    for (const Band &b : bands) {
        for (int offset : {1, 50}) { /* just above the step, and inside the band */
            const int points = b.points_above < 0 ? offset - 1 : b.points_above + offset;

            INFO("points ", points);
            std::set<int> seen = bonus_templates(points, 3000);
            std::set<int> allowed = b.rare;

            for (int t : seen) {
                CHECK(allowed.count(t) == 1);
            }
            CHECK(seen == allowed);
        }
    }
}

TEST_CASE("bonus items: a step is itself still the band below, and four in five are the usual things")
{
    BlankWorld w;

    set_treasures();
    srandom(12);
    for (int n : bonus_numbers) {
        define_items({n});
    }
    for (size_t k = 0; k + 1 < sizeof(bands) / sizeof(bands[0]); k++) {
        const Band &above = bands[k], &below = bands[k + 1];
        std::set<int> seen = bonus_templates(above.points_above, 3000);

        INFO("step ", above.points_above);
        CHECK(seen == below.rare); /* exactly at the step: still the band below */
    }
    int usual = 0;
    const int rolls = 4000;

    bonus_templates(0, rolls, &usual);
    /* the usual things are 4/5 of the rolls, and a share of the rarer fifth are usual things too */
    CHECK(usual > rolls * 78 / 100);
    CHECK(usual < rolls * 92 / 100);
}

TEST_CASE("bonus items: a world without the tables gives none")
{
    BlankWorld w;

    CHECK_FALSE(game().populator.bonus_item(make_npc({.name = "Carrier"})));
}

TEST_CASE("bonus items: the item is made from the template and told in the log")
{
    BlankWorld w;
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y});

    set_treasures();
    srandom(3);
    for (int n : bonus_numbers) {
        define_item_template(n, {.name = "treasure"});
    }
    Item it = game().populator.bonus_item(c);

    REQUIRE(it);
    CHECK(std::string(it->name) == "treasure");
    CHECK(it->temp != 0);
    CHECK(it->used == USE_ACTIVE);
}

namespace {

/* the eight classes a belt can be made for, each able to have a few attributes and skills */
struct Races {
    Races()
    {
        const int all[] = {CT_MERCENARY_M,   CT_TEMPLAR_M,     CT_HARAKIM_M,  CT_SEYANDU_M,
                           CT_ARCHTEMPLAR_M, CT_ARCHHARAKIM_M, CT_SORCERER_M, CT_WARRIOR_M};

        for (int t : all) {
            define_char_template(t, {.name = "Class", .attrib = 0});
            struct character &c = world.char_templates[t];

            for (int a = 0; a < MAXATTRIB; a++) {
                c.attrib[a][ST_MAX] = 40;
            }
            c.hp[ST_MAX] = 200;
            c.end[ST_MAX] = 200;
            c.mana[ST_MAX] = 200;
            c.skill[SK_SWORD][ST_MAX] = 30;
            c.skill[SK_DAGGER][ST_MAX] = 7;
            c.skill[SK_HEAL][ST_MAX] = 50;
        }
    }
};

void define_belt()
{
    define_item_template(IT_BELT, {.name = "belt", .flags = IF_TAKE});
    world.item_templates[IT_BELT].power = 10;
    world.item_templates[IT_BELT].value = 100;
}

} // namespace

TEST_CASE("rainbow belt: none for a private; for the others a belt that is forgotten as a template and named as a belt")
{
    BlankWorld w;
    Races races;
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y});

    srandom(4);
    define_belt();
    c->points_tot = 0;
    CHECK_FALSE(game().populator.bonus_belt(c));

    c->points_tot = Ranks::start[3];
    REQUIRE(c.rank() > 0);
    Item belt = game().populator.bonus_belt(c);

    REQUIRE(belt);
    CHECK(belt->temp == 0);
    CHECK(belt->sprite[0] == game().sprites.number(Picture::rainbow_belt));
    CHECK(std::string(belt->name) == "Rainbow Belt");
    CHECK(std::string(belt->reference) == "rainbow belt");
    CHECK(std::string(belt->description) == "An ancient belt. It seems to be highly magical");
}

TEST_CASE("rainbow belt: five points of power and ten thousand of value for each skill it may hold, one to the rank "
          "less one")
{
    BlankWorld w;
    Races races;
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y});

    srandom(5);
    define_belt();
    for (int rank : {1, 2, 5, 12}) {
        c->points_tot = Ranks::start[rank - 1];
        REQUIRE(c.rank() == rank);
        std::set<int> counts;

        for (int n = 0; n < 400; n++) {
            Item belt = game().populator.bonus_belt(c);

            REQUIRE(belt);
            const int j = (belt->power - 10) / 5;

            CHECK(belt->power == 10 + 5 * j);
            CHECK(belt->value == 100 + 10000 * (unsigned)j);
            CHECK(j >= 1);
            CHECK(j <= (rank > 1 ? rank - 1 : 1));
            counts.insert(j);
            belt->used = USE_EMPTY;
        }
        INFO("rank ", rank);
        CHECK(counts.count(1) == 1);
        CHECK((int)counts.size() == std::max(1, rank - 1)); /* every count from one to the rank less one turns up */
    }
}

TEST_CASE("rainbow belt: only what the class can have is on the belt, raised to at most the caps, asking no more than "
          "it can reach")
{
    BlankWorld w;
    Races races;
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y});

    srandom(6);
    define_belt();
    c->points_tot = Ranks::start[RANKS - 2];
    int belts = 0, worn_skills = 0, worn_attribs = 0, pools = 0;

    for (int n = 0; n < 1500; n++) {
        Item belt = game().populator.bonus_belt(c);

        REQUIRE(belt);
        belts++;
        for (int s = 0; s < MAXSKILL; s++) {
            if (s == SK_SWORD || s == SK_DAGGER || s == SK_HEAL) {
                CHECK(belt->skill[s][IB_WORN] <= 12);
                CHECK(belt->skill[s][IB_REQUIRED] <= (s == SK_SWORD ? 30 : s == SK_DAGGER ? 7 : 50));
                worn_skills += belt->skill[s][IB_WORN] != 0;
            } else {
                CHECK(belt->skill[s][IB_WORN] == 0); /* a class with no maximum for it never learns it */
                CHECK(belt->skill[s][IB_REQUIRED] == 0);
            }
        }
        for (int a = 0; a < MAXATTRIB; a++) {
            CHECK(belt->attrib[a][IB_WORN] <= 12);
            CHECK(belt->attrib[a][IB_REQUIRED] <= 40);
            worn_attribs += belt->attrib[a][IB_WORN] != 0;
        }
        CHECK(belt->hp[IB_WORN] <= 60);
        CHECK(belt->end[IB_WORN] <= 60);
        CHECK(belt->mana[IB_WORN] <= 60);
        CHECK(belt->armor[0] <= 12);
        CHECK(belt->hp[IB_REQUIRED] <= 200);
        pools += belt->hp[IB_WORN] != 0 || belt->end[IB_WORN] != 0 || belt->mana[IB_WORN] != 0;
        belt->used = USE_EMPTY;
    }
    CHECK(belts == 1500);
    CHECK(worn_skills > 0);
    CHECK(worn_attribs > 0);
    CHECK(pools > 0);
}

TEST_CASE("rainbow belt: the requirement is the base of its kind plus the raised value times up to six, or none for "
          "the skills that have none")
{
    BlankWorld w;
    Races races;
    Character c = make_npc({.name = "Carrier", .x = ARENA_X, .y = ARENA_Y});

    srandom(7);
    define_belt();
    c->points_tot = Ranks::start[8];
    bool saw_attrib = false, saw_pool = false, saw_skill = false, sword_without = false, heal_with = false;

    for (int n = 0; n < 2000; n++) {
        Item belt = game().populator.bonus_belt(c);

        REQUIRE(belt);
        for (int a = 0; a < MAXATTRIB; a++) {
            if (belt->attrib[a][IB_WORN]) { /* ten plus the raised value times 0 to 6, never above the class's 40 */
                saw_attrib = true;
                CHECK(belt->attrib[a][IB_REQUIRED] >= 10);
                CHECK(belt->attrib[a][IB_REQUIRED] <= std::min(40, 10 + 6 * belt->attrib[a][IB_WORN]));
            }
        }
        if (belt->hp[IB_WORN]) { /* fifty plus ... */
            saw_pool = true;
            CHECK(belt->hp[IB_REQUIRED] >= 50);
            CHECK(belt->hp[IB_REQUIRED] <= std::min(200, 50 + 6 * belt->hp[IB_WORN]));
        }
        if (belt->skill[SK_HEAL][IB_WORN]) { /* healing asks from zero up */
            saw_skill = true;
            heal_with = true;
            CHECK(belt->skill[SK_HEAL][IB_REQUIRED] <= std::min(50, 6 * belt->skill[SK_HEAL][IB_WORN]));
        }
        if (belt->skill[SK_SWORD][IB_WORN]) { /* the sword asks nothing: it must be learnt on the way */
            sword_without = true;
            CHECK(belt->skill[SK_SWORD][IB_REQUIRED] == 0);
        }
        belt->used = USE_EMPTY;
    }
    CHECK(saw_attrib);
    CHECK(saw_pool);
    CHECK(saw_skill);
    CHECK(sword_without);
    CHECK(heal_with);
}

TEST_CASE("rainbow belt: a belt is made for a base class mostly at the low ranks and an advanced one mostly at the "
          "high ranks")
{
    BlankWorld w;
    const int base[] = {CT_MERCENARY_M, CT_TEMPLAR_M, CT_HARAKIM_M};
    const int advanced[] = {CT_SEYANDU_M, CT_ARCHTEMPLAR_M, CT_ARCHHARAKIM_M, CT_SORCERER_M, CT_WARRIOR_M};
    int previous = -1;

    srandom(9);
    for (int rank = 1; rank < RANKS; rank++) {
        int adv = 0, base_n = 0;
        const int n = 6000;
        std::map<int, int> per_class;

        for (int k = 0; k < n; k++) {
            per_class[Populator::belt_race(rank)]++;
        }
        for (int a : advanced) {
            adv += per_class[a];
        }
        for (int b : base) {
            base_n += per_class[b];
        }
        CHECK(adv + base_n == n); /* always one of the eight */
        const int expect = (5 + 90 * (rank - 1) / (RANKS - 2)) * n / 100;

        CHECK(abs(adv - expect) < n / 20); /* about 5% at rank 1 up to about 95% at the top */
        CHECK(adv >= previous - n / 20);   /* never favouring the advanced less as the rank rises */
        previous = adv;
        if (rank == 1 || rank == RANKS - 1) { /* within its group each class is about as likely as the others */
            for (int b : base) {
                const bool even = abs(per_class[b] - base_n / 3) < base_n / 6 + 1, few = base_n < 600,
                           fine = even || few;

                CHECK(fine);
            }
            for (int a : advanced) {
                const bool even_adv = abs(per_class[a] - adv / 5) < adv / 10 + 1, few_adv = adv < 600,
                           fine_adv = even_adv || few_adv;

                CHECK(fine_adv);
            }
        }
    }
}

TEST_SUITE("content")
{
    TEST_CASE("rainbow belt: made for the shipped classes, its skills and requirements are ones a single race can have "
              "and reach")
    {
        OpenWorld w;

        srandom(5);
        game().item_pool.init();
        const int races[] = {CT_MERCENARY_M,   CT_TEMPLAR_M,     CT_HARAKIM_M,  CT_SEYANDU_M,
                             CT_ARCHTEMPLAR_M, CT_ARCHHARAKIM_M, CT_SORCERER_M, CT_WARRIOR_M};
        const int cn = Character::create(CT_MERCENARY_M, 0).nr();
        int belts = 0, bad_for_one_race = 0, warcry_and_blast = 0, concentrate_and_two_handed = 0;
        std::vector<int> made_for(8, 0);

        capture_stderr([&] {
            std::vector<int> points = {0, 49};
            for (int r = 0; r < RANKS - 1; r++) {
                points.push_back(Ranks::start[r]);
            }
            for (int p : points) {
                for (int round = 0; round < (p > 8000000 ? 1500 : 150); round++) {
                    world.chars[cn].points_tot = p;
                    int in = game().populator.bonus_belt(Character(cn)).nr();
                    if (!in) {
                        continue;
                    }
                    belts++;
                    const struct item &it = world.items[in];
                    bool one_race_does_both = false;

                    for (int k = 0; k < 8; k++) {
                        const struct character &t = world.char_templates[races[k]];
                        bool has_all = true, reaches_all = true;

                        for (int s = 0; s < MAXSKILL; s++) {
                            if (it.skill[s][IB_WORN] && !t.skill[s][ST_MAX]) {
                                has_all = false;
                            }
                            if (it.skill[s][IB_REQUIRED] > t.skill[s][ST_MAX]) {
                                reaches_all = false;
                            }
                        }
                        for (int a = 0; a < MAXATTRIB; a++) {
                            if (it.attrib[a][IB_REQUIRED] > t.attrib[a][ST_MAX]) {
                                reaches_all = false;
                            }
                        }
                        if (it.hp[IB_REQUIRED] > t.hp[ST_MAX] || it.end[IB_REQUIRED] > t.end[ST_MAX] ||
                            it.mana[IB_REQUIRED] > t.mana[ST_MAX]) {
                            reaches_all = false;
                        }
                        made_for[k] += has_all && reaches_all;
                        one_race_does_both |= has_all && reaches_all;
                    }
                    bad_for_one_race += !one_race_does_both;
                    warcry_and_blast += it.skill[SK_WARCRY][IB_WORN] && it.skill[SK_BLAST][IB_WORN];
                    concentrate_and_two_handed += it.skill[SK_CONCEN][IB_WORN] && it.skill[SK_TWOHAND][IB_WORN];
                    world.items[in].used = USE_EMPTY;
                }
            }
        });
        CHECK(belts > 1000);
        CHECK(bad_for_one_race == 0); /* some one race has every skill on the belt and reaches every requirement */
        CHECK(warcry_and_blast == 0); /* no race has both */
        CHECK(concentrate_and_two_handed == 0);
        for (int k = 0; k < 8; k++) {
            CHECK(made_for[k] > 0); /* and some belt suits each race */
        }
    }
}

namespace {

constexpr int WOLF = FIXTURE_CHAR_TEMPLATE - 1; /* a respawning template of the test's own */
constexpr int BEAR = FIXTURE_CHAR_TEMPLATE - 2;

/* a respawning monster template that stands at the arena */
void define_monster(int temp)
{
    define_char_template(temp, {.name = "Beast", .flags = CF_RESPAWN});
    world.char_templates[temp].x = ARENA_X;
    world.char_templates[temp].y = ARENA_Y;
}

/* a live instance of the template, standing on a tile of its own (row 0, 1, ...) */
Character spawn(int temp, int row)
{
    Character c = Character::create(temp, 0);

    REQUIRE(c);
    REQUIRE(c.place_at(ARENA_X + 2 + row, ARENA_Y + 10));
    return c;
}

int timers(int temp)
{
    int n = 0;

    for (int m = 1; m < MAXEFFECT; m++) {
        n += Effect(m)->used == USE_ACTIVE && Effect(m)->type == FX_RESPAWNTIMER &&
             Effect(m)->data[FXD_TEMPLATE] == (unsigned)temp;
    }
    return n;
}

} // namespace

TEST_CASE("resetting a character template: its points are what its attributes, pools and skills would cost, but not "
          "for perception, stealth and locks")
{
    BlankWorld w;

    define_char_template(
            WOLF, {.name = "Wolf", .flags = CF_RESPAWN, .attrib = 12, .skill = 5, .hp = 52, .end = 51, .mana = 53});
    world.char_templates[WOLF].skill[SK_PERCEPT][ST_BARE] = 90; /* these three cost nothing */
    world.char_templates[WOLF].skill[SK_STEALTH][ST_BARE] = 90;
    world.char_templates[WOLF].skill[SK_LOCK][ST_BARE] = 90;
    game().populator.reset_char(CharTemplate(WOLF));

    int expected = 0;

    for (int a = 0; a < MAXATTRIB; a++) {
        for (int m = 10; m < 12; m++) {
            expected += RaiseCost::attrib(m, 3);
        }
    }
    for (int m = 50; m < 52; m++) {
        expected += RaiseCost::hp(m, 3);
    }
    expected += RaiseCost::end(50, 2);
    for (int m = 50; m < 53; m++) {
        expected += RaiseCost::mana(m, 3);
    }
    for (int s = 0; s < MAXSKILL; s++) {
        if (s == SK_PERCEPT || s == SK_STEALTH || s == SK_LOCK) {
            continue;
        }
        for (int m = 1; m < 5; m++) {
            expected += RaiseCost::skill(m, 2);
        }
    }
    CHECK(world.char_templates[WOLF].points_tot == expected);
    CHECK(expected > 0);
}

TEST_CASE("resetting a character template: the mist one of them is about to come out of is taken away too")
{
    BlankWorld w;
    define_char_template(WOLF, {.name = "Wolf", .flags = CF_RESPAWN});
    CharTemplate(WOLF)->x = ARENA_X + 7;
    CharTemplate(WOLF)->y = ARENA_Y;
    Tile::at(ARENA_X + 7, ARENA_Y)->flags = MF_MOVEBLOCK | MF_BANK;
    Effect mist(fx_add_effect(FX_RESPAWNMIST, 3, ARENA_X + 7, ARENA_Y, WOLF));
    Effect late(fx_add_effect(FX_RESPAWNMIST, 9, ARENA_X + 9, ARENA_Y, WOLF)); /* its wolf stands there already */

    game().populator.reset_char(CharTemplate(WOLF));
    const bool still_mist = mist->used == USE_ACTIVE && mist->type == FX_RESPAWNMIST;
    CHECK_FALSE(still_mist);
    CHECK(late->used == USE_ACTIVE);
    CHECK(Tile::at(ARENA_X + 7, ARENA_Y)->flags == MF_BANK);
}

TEST_CASE("resetting a character template: numbers out of range, empty templates and ones that do not respawn are left "
          "alone")
{
    BlankWorld w;

    define_monster(WOLF);
    define_char_template(BEAR, {.name = "Bear", .flags = 0, .attrib = 20}); /* no CF_RESPAWN */
    Character wolf = spawn(WOLF, 0), bear = spawn(BEAR, 1);

    for (int n : {0, -1, MAXTCHARS, MAXTCHARS + 5, BEAR, FIXTURE_CHAR_TEMPLATE - 3 /* an empty one */}) {
        game().populator.reset_char(CharTemplate(n));
    }
    CHECK(wolf->used == USE_ACTIVE);
    CHECK(bear->used == USE_ACTIVE);
    CHECK(world.char_templates[BEAR].points_tot == 0);
    CHECK(timers(WOLF) == 0);
    CHECK(timers(BEAR) == 0);
}

TEST_CASE("resetting a character template: its live instances go with their things, the others stay, and one respawn "
          "timer is set")
{
    BlankWorld w;

    define_monster(WOLF);
    define_monster(BEAR);
    Character wolf1 = spawn(WOLF, 0), wolf2 = spawn(WOLF, 1), bear = spawn(BEAR, 2);
    Item loot = carry_item(wolf1, Carried::pack, 4, {.name = "pelt"});

    game().populator.reset_char(CharTemplate(WOLF));
    CHECK(wolf1->used == USE_EMPTY);
    CHECK(wolf2->used == USE_EMPTY);
    CHECK(loot->used == USE_EMPTY); /* what they carried is gone too */
    CHECK(Tile::at(ARENA_X + 2, ARENA_Y + 10)->ch == 0);
    CHECK(bear->used == USE_ACTIVE);
    CHECK(timers(WOLF) == 1);
    CHECK(timers(BEAR) == 0);
    for (int m = 1; m < MAXEFFECT; m++) {
        if (Effect(m)->used == USE_ACTIVE && Effect(m)->type == FX_RESPAWNTIMER) {
            CHECK(Effect(m)->duration == seconds(10));
            CHECK(Effect(m)->data[FXD_X] == (unsigned)ARENA_X);
            CHECK(Effect(m)->data[FXD_Y] == (unsigned)ARENA_Y);
        }
    }
}

TEST_CASE("resetting a character template: waiting respawn timers of it are replaced, those of others stay; a body is "
          "not an instance")
{
    BlankWorld w;

    define_monster(WOLF);
    define_monster(BEAR);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 100, 200, 200, WOLF);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 100, 210, 200, WOLF);
    fx_add_effect(FX_RESPAWNTIMER, TICKS * 100, 220, 200, BEAR);
    CHECK(timers(WOLF) == 2);
    game().populator.reset_char(CharTemplate(WOLF));
    CHECK(timers(WOLF) == 1); /* both replaced by the one new */
    CHECK(timers(BEAR) == 1);
}

TEST_CASE("resetting a character template: its graves are emptied, the body goes and the grave no longer holds it")
{
    BlankWorld w;

    define_monster(WOLF);
    define_monster(BEAR);
    Character wolf_body = spawn(WOLF, 0), bear_body = spawn(BEAR, 1);
    Item wolf_grave = make_item({.name = "grave", .driver = IDR_TOMB, .x = ARENA_X + 5, .y = ARENA_Y + 12});
    Item bear_grave = make_item({.name = "grave", .driver = IDR_TOMB, .x = ARENA_X + 6, .y = ARENA_Y + 12});

    wolf_body->flags |= CF_BODY;
    bear_body->flags |= CF_BODY;
    TombData(wolf_grave).set_body((unsigned)wolf_body.nr());
    TombData(bear_grave).set_body((unsigned)bear_body.nr());
    game().populator.reset_char(CharTemplate(WOLF));
    CHECK(wolf_body->used == USE_EMPTY);
    CHECK(TombData(wolf_grave).body() == 0u);
    CHECK(bear_body->used == USE_ACTIVE);
    CHECK(TombData(bear_grave).body() == (unsigned)bear_body.nr());
}

TEST_CASE("resetting a character template: one that is not active is cleared away but no respawn is scheduled")
{
    BlankWorld w;

    define_monster(WOLF);
    Character wolf = spawn(WOLF, 0);

    world.char_templates[WOLF].used = USE_NONACTIVE;
    game().populator.reset_char(CharTemplate(WOLF));
    CHECK(wolf->used == USE_EMPTY);
    CHECK(timers(WOLF) == 0);
}

namespace {

constexpr int SIGN = FIXTURE_ITEM_TEMPLATE - 3; /* item templates of the test's own */
constexpr int DOOR = FIXTURE_ITEM_TEMPLATE - 4;

/* an item made from the template and put on the tile (the template's own flags decide whether it can be taken) */
Item place_instance(int temp, int x, int y)
{
    Item it = Item::create(temp);

    REQUIRE(it);
    REQUIRE(it.drop_at(x, y));
    return it;
}

} // namespace

TEST_CASE("resetting an item template: an instance that can be taken, used or looked at is the template again where it "
          "was")
{
    BlankWorld w;

    define_item_template(SIGN, {.name = "sign", .flags = IF_TAKE, .value = 50});
    Item it = place_instance(SIGN, ARENA_X + 3, ARENA_Y);
    Item carried = Item::create(SIGN);
    Character c = make_player({.name = "Bearer"});

    carried->carried = (unsigned)c.nr();
    c->item[2] = (unsigned)carried.nr();
    it->value = 9999;
    carried->value = 8888;
    copy_text(it->name, "changed");
    game().populator.reset_item(ItemTemplate(SIGN));
    CHECK(it->value == 50u);
    CHECK(std::string(it->name) == "sign");
    CHECK(it->temp == SIGN);
    CHECK(it->x == ARENA_X + 3);
    CHECK(it->y == ARENA_Y);
    CHECK(Tile::at(ARENA_X + 3, ARENA_Y)->it == (unsigned)it.nr());
    CHECK(carried->value == 50u);
    CHECK(carried->carried == (unsigned)c.nr()); /* still carried by the same */
}

TEST_CASE("resetting an item template: a placed item keeps the values that are its own")
{
    BlankWorld w;

    define_item_template(SIGN, {.name = "sign", .flags = IF_LOOK, .value = 50, .sprite = 10});
    Item it = place_instance(SIGN, ARENA_X + 3, ARENA_Y);

    copy_text(it->name, "bank");
    copy_text(it->reference, "board");
    copy_text(it->description, "Money.");
    it->sprite[0] = 11;
    it->active = 1;
    it->data[2] = 22;
    it->data[3] = 33;
    it->value = 9999;
    it->own = OWN_NAME | OWN_REFERENCE | OWN_DESCRIPTION | OWN_SPRITE | OWN_ACTIVE | own_slot(2);
    game().populator.reset_item(ItemTemplate(SIGN));
    CHECK(std::string(it->name) == "bank");
    CHECK(std::string(it->reference) == "board");
    CHECK(std::string(it->description) == "Money.");
    CHECK(it->sprite[0] == 11);
    CHECK(it->active == 1u);
    CHECK(it->data[2] == 22u);
    CHECK(it->data[3] == 0u); /* not its own */
    CHECK(it->value == 50u);
    CHECK(it->x == ARENA_X + 3);
    const uint32_t own = it->own;
    game().populator.reset_item(ItemTemplate(SIGN)); /* and it still is its own the next time */
    CHECK(it->own == own);
    CHECK(std::string(it->name) == "bank");

    it->own = OWN_NAME; /* the others go back to the template's */
    game().populator.reset_item(ItemTemplate(SIGN));
    CHECK(std::string(it->name) == "bank");
    CHECK(std::string(it->reference) != "board");
    CHECK(it->sprite[0] == 10);
    CHECK(it->active == 0u);
}

TEST_CASE("resetting an item template: a door that is open on the map stays open, a pentagram is left alone")
{
    BlankWorld w;

    define_item_template(DOOR, {.name = "door", .flags = IF_LOOK | IF_MOVEBLOCK, .driver = IDR_DOOR});
    define_item_template(SIGN, {.name = "star", .flags = IF_LOOK, .driver = IDR_PENTAGRAM});
    Item open = place_instance(DOOR, ARENA_X + 3, ARENA_Y), closed = place_instance(DOOR, ARENA_X + 5, ARENA_Y);
    Item star = place_instance(SIGN, ARENA_X + 7, ARENA_Y);

    open->active = 1;
    open->own = OWN_ACTIVE;
    star->data[1] = 77; /* a guard it made */
    game().populator.reset_item(ItemTemplate(DOOR));
    game().populator.reset_item(ItemTemplate(SIGN));
    CHECK_FALSE(open.has(IF_MOVEBLOCK));
    CHECK(closed.has(IF_MOVEBLOCK));
    CHECK(star->data[1] == 77u);
}

TEST_CASE("resetting an item template: a thing nobody can take, look at or use stays an item on its tile")
{
    BlankWorld w;

    define_item_template(DOOR, {.name = "bush", .flags = IF_MOVEBLOCK | IF_SIGHTBLOCK, .sprite = 4321});
    Item it = place_instance(DOOR, ARENA_X + 3, ARENA_Y);
    Tile tile = Tile::at(ARENA_X + 3, ARENA_Y);

    it->sprite[0] = 1;
    game().populator.reset_item(ItemTemplate(DOOR));
    CHECK(it->used == USE_ACTIVE);
    CHECK(it->sprite[0] == 4321);
    CHECK(tile->it == (unsigned)it.nr());
    CHECK(tile->fsprite == 0);
}

TEST_CASE("resetting an item template: a carried instance is set anew too; spells and other templates stay")
{
    BlankWorld w;

    define_item_template(DOOR, {.name = "bush", .flags = IF_MOVEBLOCK, .sprite = 4321});
    define_item_template(SIGN, {.name = "sign", .flags = IF_TAKE, .value = 50});
    Character c = make_player({.name = "Bearer"});
    Item held = Item::create(DOOR);
    Item spell = Item::create(SIGN);
    Item other = place_instance(SIGN, ARENA_X + 3, ARENA_Y);

    held->carried = (unsigned)c.nr();
    c->item[0] = (unsigned)held.nr();
    spell->flags |= IF_SPELL;
    spell->value = 777;
    other->value = 555;
    held->value = 321;
    game().populator.reset_item(ItemTemplate(DOOR));
    CHECK(held->used == USE_ACTIVE); /* not erased: it is carried */
    CHECK(held->value == 0u);
    game().populator.reset_item(ItemTemplate(SIGN));
    CHECK(spell->value == 777u); /* a spell made from the template keeps its own values */
    CHECK(other->value == 50u);
}

TEST_CASE("resetting an item template: numbers below two (the blank item) and out of range do nothing")
{
    BlankWorld w;

    define_item_template(SIGN, {.name = "sign", .flags = IF_TAKE, .value = 50});
    Item it = place_instance(SIGN, ARENA_X + 3, ARENA_Y);

    it->value = 9999;
    for (int n : {-1, 0, 1, MAXTITEM, MAXTITEM + 4}) {
        game().populator.reset_item(ItemTemplate(n));
    }
    CHECK(it->value == 9999u);
}

TEST_CASE("the world's tick: one character template is reset each minute, in number order, and the number wraps round "
          "to none")
{
    BlankWorld w;
    const int minute = TICKS * 60;

    define_monster(WOLF);
    Character wolf = spawn(WOLF, 0);

    globals()->ticker = minute - 1; /* not yet a minute since the start */
    game().populator.tick();
    CHECK(wolf->used == USE_ACTIVE);

    globals()->ticker = minute; /* template 1 is reset: nothing there, and the wolf is not 1 */
    game().populator.tick();
    CHECK(wolf->used == USE_ACTIVE);

    globals()->ticker = WOLF * minute;
    game().populator.tick();
    CHECK(wolf->used == USE_EMPTY);
    CHECK(timers(WOLF) == 1);

    Character again = spawn(WOLF, 1);

    game().populator.tick(); /* the same minute: not again */
    CHECK(again->used == USE_ACTIVE);
    globals()->ticker = WOLF * minute + minute - 1;
    game().populator.tick();
    CHECK(again->used == USE_ACTIVE);
    globals()->ticker = (MAXTCHARS + WOLF) * minute; /* the next round of numbers */
    game().populator.tick();
    CHECK(again->used == USE_EMPTY);

    Character third = spawn(WOLF, 2);

    globals()->ticker = 2 * MAXTCHARS * minute; /* number 0: nobody, but the minute is used */
    game().populator.tick();
    CHECK(third->used == USE_ACTIVE);
}

TEST_CASE("the world's tick: a template asked for by number is reset at once and the asking is cleared, for characters "
          "and items alike")
{
    BlankWorld w;

    define_monster(WOLF);
    define_item_template(SIGN, {.name = "sign", .flags = IF_TAKE, .value = 50});
    Character wolf = spawn(WOLF, 0);
    Item it = place_instance(SIGN, ARENA_X + 3, ARENA_Y);

    it->value = 1234;
    globals()->ticker = 5;
    globals()->reset_char = WOLF;
    globals()->reset_item = SIGN;
    game().populator.tick();
    CHECK(wolf->used == USE_EMPTY);
    CHECK(it->value == 50u);
    CHECK(globals()->reset_char == 0);
    CHECK(globals()->reset_item == 0);
}

TEST_CASE("wiping the world: every character, takeable item, grave and effect goes, and the jobs and counters are "
          "cleared")
{
    BlankWorld w;

    define_monster(WOLF);
    Character wolf = spawn(WOLF, 0);
    Character player = make_player({.name = "Player"});
    Item loose = make_item({.name = "pebble", .x = ARENA_X + 3, .y = ARENA_Y});
    Item carried = carry_item(player, Carried::pack, 0);
    Item wall = make_item({.name = "wall", .flags = 0, .x = ARENA_X + 4, .y = ARENA_Y});
    Item grave = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X + 6, .y = ARENA_Y});

    fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, 200, 200, WOLF);
    globals()->reset_char = 5;
    globals()->reset_item = 6;
    globals()->total_online_time = 99;
    globals()->uptime = 77;
    game().populator.wipe();
    CHECK(wolf->used == USE_EMPTY);
    CHECK(player->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->ch == 0u);
    CHECK(loose->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 3, ARENA_Y)->it == 0u);
    CHECK(carried->used == USE_EMPTY);
    CHECK(grave->used == USE_EMPTY);
    CHECK(wall->used == USE_ACTIVE); /* the built world stays */
    CHECK(effects_of(FX_RESPAWNTIMER) == 0);
    CHECK(globals()->reset_char == 0);
    CHECK(globals()->reset_item == 0);
    CHECK(globals()->total_online_time == 0);
    CHECK(globals()->uptime == 0);
}

TEST_CASE("populating: every template with no live instance gets its respawn, the ones with an instance or no respawn "
          "flag do not")
{
    BlankWorld w;

    define_monster(WOLF);
    define_monster(BEAR);
    define_char_template(BEAR - 1, {.name = "Statue", .flags = 0});
    define_monster(BEAR - 2);
    Character wolf = spawn(WOLF, 0);
    Character body = spawn(BEAR - 2, 1); /* only a body of it: it counts as none */

    body->flags |= CF_BODY;
    game().populator.populate();
    CHECK(wolf->used == USE_ACTIVE);
    CHECK(timers(WOLF) == 0);
    CHECK(timers(BEAR) == 1);
    CHECK(timers(BEAR - 1) == 0); /* it does not respawn */
    CHECK(timers(BEAR - 2) == 1);
    CHECK(body->used == USE_EMPTY); /* and the reset took the body away too */
}

TEST_CASE("removing: the players, their corpses and what they carry, wear or keep stay; NPCs and loose things go")
{
    BlankWorld w;

    define_monster(WOLF);
    Character player = make_player({.name = "Player"});
    Character wolf = spawn(WOLF, 0);
    Item pack = carry_item(player, Carried::pack, 3);
    Item worn = carry_item(player, Carried::worn, WN_HEAD);
    Item spell = carry_item(player, Carried::pack, 4);
    Item hand = carry_item(player, Carried::hand);
    Item depot = carry_item(player, Carried::pack, 5);
    Item wolfs = carry_item(wolf, Carried::pack, 0);
    Item loose = make_item({.name = "pebble", .x = ARENA_X + 3, .y = ARENA_Y});
    Item wall = make_item({.name = "wall", .flags = 0, .x = ARENA_X + 4, .y = ARENA_Y});
    Character own_body = spawn(WOLF, 1), foreign_body = spawn(WOLF, 2);

    player->item[4] = 0;
    player->spell[2] = (unsigned)spell.nr();
    player->item[5] = 0;
    player->depot[7] = (unsigned)depot.nr();
    own_body->flags |= CF_BODY;
    own_body->corpse.was_player = 1;
    foreign_body->flags |= CF_BODY;
    game().populator.remove();

    CHECK(player->used == USE_ACTIVE);
    CHECK(pack->used == USE_ACTIVE);
    CHECK(worn->used == USE_ACTIVE);
    CHECK(spell->used == USE_ACTIVE);
    CHECK(hand->used == USE_ACTIVE);
    CHECK(depot->used == USE_ACTIVE);
    CHECK(own_body->used != USE_EMPTY);
    CHECK(wolf->used == USE_EMPTY);
    CHECK(wolfs->used == USE_EMPTY); /* what it carried goes with it */
    CHECK(foreign_body->used == USE_EMPTY);
    CHECK(loose->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 3, ARENA_Y)->it == 0u);
    CHECK(wall->used == USE_ACTIVE); /* the built world stays */
    CHECK(Tile::at(ARENA_X + 4, ARENA_Y)->it == (unsigned)wall.nr());
}

TEST_CASE("removing: a grave stays for a player who is still there and goes for a character that is gone; a lit loose "
          "item takes its light with it")
{
    BlankWorld w;

    define_monster(WOLF);
    Character player = make_player({.name = "Player"});
    Character wolf = spawn(WOLF, 0);
    Item mine = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X + 5, .y = ARENA_Y});
    Item theirs = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X + 7, .y = ARENA_Y});
    Item torch = make_item({.name = "torch", .x = ARENA_X + 12, .y = ARENA_Y + 12});

    TombData(mine).set_body((unsigned)player.nr());
    TombData(theirs).set_body((unsigned)wolf.nr());
    torch->light[0] = 30;
    game().map.add_light(ARENA_X + 12, ARENA_Y + 12, 30);
    CHECK(Tile::at(ARENA_X + 12, ARENA_Y + 12)->light > 0);
    game().populator.remove();
    CHECK(mine->used == USE_ACTIVE);
    CHECK(theirs->used == USE_EMPTY);
    CHECK(torch->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 12, ARENA_Y + 12)->light == 0);
}

TEST_CASE("removing: the respawn timers go, the effects of characters that are gone go with what they drew, the others "
          "stay")
{
    BlankWorld w;

    define_monster(WOLF);
    Character player = make_player({.name = "Player"});
    Character wolf = spawn(WOLF, 0);

    fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, 200, 200, WOLF);
    fx_add_effect(FX_DEATHMIST, 3, 300, 310, wolf.nr());
    fx_add_effect(FX_DEATHMIST, 3, 302, 310, player.nr());
    fx_add_effect(FX_TOMB, 3, 304, 310, MAXCHARS + 5);
    fx_add_effect(FX_UNQUEUESPELL, 3, player.nr(), 0, 0);
    fx_add_effect(FX_UNQUEUESPELL, 3, wolf.nr(), 0, 0);
    int anim = fx_add_effect(FX_ITEMANIM, 3, 0, 55, 0).nr();
    Effect(anim)->data[FXD_ANIM_MONSTER] = 7;
    fx_add_effect(FX_RESPAWNMIST, 4, 306, 310, 0);
    fx_add_effect(FX_RESPAWNMIST, 12, 308, 310, 0);
    Tile::at(300, 310)->flags |= MF_GFX_DEATH;
    Tile::at(304, 310)->flags |= MF_MOVEBLOCK | MF_GFX_TOMB;
    Tile::at(306, 310)->flags |= MF_MOVEBLOCK | MF_GFX_DEATH;
    Tile::at(308, 310)->flags |= MF_MOVEBLOCK;
    game().populator.remove();

    CHECK(Effect(anim)->used != USE_EMPTY); /* an item's animation runs out, but no monster comes of it */
    CHECK(Effect(anim)->data[FXD_ANIM_MONSTER] == 0);
    CHECK(effects_of(FX_RESPAWNTIMER) == 0);
    CHECK(effects_of(FX_RESPAWNMIST) == 0);
    CHECK(effects_of(FX_TOMB) == 0);
    CHECK(effects_of(FX_DEATHMIST) == 1); /* the player's stays */
    CHECK(effects_of(FX_UNQUEUESPELL) == 1);
    CHECK((Tile::at(300, 310)->flags & MF_GFX_DEATH) == 0);
    CHECK((Tile::at(304, 310)->flags & (MF_MOVEBLOCK | MF_GFX_TOMB)) == 0);
    CHECK((Tile::at(306, 310)->flags & (MF_MOVEBLOCK | MF_GFX_DEATH)) == 0); /* a short mist blocked while it ran */
    CHECK((Tile::at(308, 310)->flags & MF_MOVEBLOCK) != 0);                  /* a long one's block is not undone */
}

TEST_CASE("removing: a player is no longer fighting, following or accompanied by a character that is gone")
{
    BlankWorld w;

    define_monster(WOLF);
    Character player = make_player({.name = "Player"});
    Character other = make_player({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
    Character wolf = spawn(WOLF, 0);

    player->attack_cn = (unsigned short)wolf.nr();
    player->skill_target1 = (unsigned short)wolf.nr();
    player->current_enemy = (unsigned short)wolf.nr();
    player->enemy[1] = (unsigned short)wolf.nr();
    player->enemy[2] = (unsigned short)other.nr();
    player->player.companion = (unsigned short)wolf.nr();
    game().populator.remove();
    CHECK(player->attack_cn == 0);
    CHECK(player->skill_target1 == 0);
    CHECK(player->current_enemy == 0);
    CHECK(player->enemy[1] == 0);
    CHECK(player->enemy[2] == (unsigned short)other.nr()); /* another player is still there */
    CHECK(player->player.companion == 0);
}

TEST_CASE("the skills job: a player gets what his class has and he has not, loses what is above the class's maximum "
          "for its cost, and takes its difficulty")
{
    BlankWorld w;
    Character player = make_player({.name = "Player"});
    struct character &t = world.char_templates[FIXTURE_CHAR_TEMPLATE];

    player->skill[SK_SWORD][ST_BARE] = 0;
    t.skill[SK_SWORD][ST_BARE] = 4; /* missing: given */
    t.skill[SK_SWORD][ST_MAX] = 10;
    player->skill[SK_HEAL][ST_BARE] = 40;
    t.skill[SK_HEAL][ST_MAX] = 30; /* above the maximum: cut, and paid back */
    player->skill[SK_HEAL][ST_DIFFICULTY] = 3;
    player->skill[SK_DAGGER][ST_BARE] = 9;
    t.skill[SK_DAGGER][ST_MAX] = 20;
    t.skill[SK_DAGGER][ST_PRESET] = 6;
    t.skill[SK_DAGGER][ST_DIFFICULTY] = 5;
    player->points = 100;

    int back = 0;

    for (int v = 30; v < 40; v++) {
        back += RaiseCost::skill(v, 3);
    }
    game().populator.update_skills();
    CHECK(player->skill[SK_SWORD][ST_BARE] == 4);
    CHECK(player->skill[SK_HEAL][ST_BARE] == 30);
    CHECK(player->points == 100 + back);
    CHECK(player->skill[SK_DAGGER][ST_BARE] == 9);
    CHECK(player->skill[SK_DAGGER][ST_PRESET] == 6);
    CHECK(player->skill[SK_DAGGER][ST_MAX] == 20);
    CHECK(player->skill[SK_DAGGER][ST_DIFFICULTY] == 5);
}

TEST_CASE("the skills job: NPCs are left as they are")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Npc", .skill = 0});

    world.char_templates[FIXTURE_CHAR_TEMPLATE].skill[SK_SWORD][ST_BARE] = 4;
    game().populator.update_skills();
    CHECK(npc->skill[SK_SWORD][ST_BARE] == 0);
}

TEST_CASE("the lights job: the map's light is made again from the lit things on it, and nothing else is left over")
{
    BlankWorld w;
    Tile far = Tile::at(ARENA_X + 20, ARENA_Y + 20);
    Item lamp = make_item({.name = "lamp", .x = ARENA_X + 5, .y = ARENA_Y});
    Item lit = make_item({.name = "lit", .x = ARENA_X + 5, .y = ARENA_Y + 4});
    Character npc = make_npc({.name = "Glow", .x = ARENA_X + 5, .y = ARENA_Y + 8});
    Character body = make_npc({.name = "Corpse", .flags = CF_BODY, .x = ARENA_X + 30, .y = ARENA_Y + 12});

    lamp->light[0] = 40; /* off: its off light */
    lit->active = 1;
    lit->light[0] = 10;
    lit->light[1] = 50; /* on: its on light */
    npc->light = 30;
    body->light = 70; /* what it wears still shines, until it is taken away */
    far->light = 17;
    far->dlight = 99;
    game().populator.init_lights();
    CHECK(far->light == 0);
    CHECK(far->dlight == 0);
    const int off = Tile::at(ARENA_X + 5, ARENA_Y)->light, on = Tile::at(ARENA_X + 5, ARENA_Y + 4)->light;

    CHECK(off > 0);
    CHECK(on > off);
    CHECK(Tile::at(ARENA_X + 5, ARENA_Y + 8)->light > 0);
    CHECK(Tile::at(ARENA_X + 30, ARENA_Y + 12)->light == 70);
    game().map.remove(body);
    CHECK(Tile::at(ARENA_X + 30, ARENA_Y + 12)->light == 0);

    Item carried = carry_item(npc, Carried::pack, 0);

    carried->light[0] = 99; /* carried: it shines with its carrier, not on a tile */
    game().populator.init_lights();
    CHECK(Tile::at(ARENA_X + 5, ARENA_Y + 8)->light > 0);
}

TEST_CASE("the lights job: the light of who stands on the map is in it, as the items' light is")
{
    BlankWorld w;
    Character c = make_npc({.name = "Lamp bearer"});

    c->light = 0;
    game().populator.init_lights();
    const int dark = Tile::at(ARENA_X, ARENA_Y)->light;
    c->light = 200;
    game().populator.init_lights();
    CHECK(Tile::at(ARENA_X, ARENA_Y)->light == dark + 200);
}

TEST_CASE("a light that grows and shrinks leaves nothing behind on the tiles about, a lamp's and a bearer's")
{
    BlankWorld w;
    const Item lamp = make_item({.name = "lamp", .x = ARENA_X, .y = ARENA_Y});
    const Character npc = make_npc({.name = "Glow", .x = ARENA_X + 9, .y = ARENA_Y});

    lamp->light[0] = 37; /* dim, and bright when it is switched on */
    lamp->light[1] = 50;
    npc->light_bonus = 37;
    npc.recompute();
    game().populator.init_lights();
    const int dim = Tile::at(ARENA_X, ARENA_Y)->light;

    for (int n = 0; n < 3; n++) {
        lamp.switch_to(1);
        CHECK(Tile::at(ARENA_X, ARENA_Y)->light == dim + 13);
        CHECK(broken_light() == std::vector<std::string>());
        lamp.switch_to(0);
        CHECK(Tile::at(ARENA_X, ARENA_Y)->light == dim);
        CHECK(broken_light() == std::vector<std::string>());
        npc->light_bonus = n % 2 ? 37 : 50;
        npc.recompute();
        CHECK(npc->light == npc->light_bonus);
        CHECK(broken_light() == std::vector<std::string>());
    }
}

TEST_CASE("the lights job: an indoor tile gets its daylight worked out")
{
    BlankWorld w;
    Tile indoors = Tile::at(ARENA_X + 3, ARENA_Y + 3);

    indoors->flags |= MF_INDOORS;
    indoors->dlight = 200; /* a stale value: worked out again, and the sun's light cannot reach a roofed tile alone */
    game().populator.init_lights();
    CHECK(indoors->dlight != 200);
}

namespace {

/* the clock at this time of day (seconds of the game day), then one tick */
void tick_at(int mdtime, int mdday = 0)
{
    globals()->mdtime = mdtime - 1;
    globals()->mdday = mdday;
    game().global_tick.tick();
}

} // namespace

TEST_CASE("the time of day: dark until six, light rising to full at seven, full until ten at night, fading to dark at "
          "eleven")
{
    BlankWorld w;
    struct Row {
        int time, light;
    };
    const int hour = MD_HOUR;
    /* day 0 of the month is the new moon: no moonlight */
    const Row rows[] = {
            {1, 0},
            {6 * hour - 1, 0},
            {6 * hour, 0},
            {6 * hour + 1800, 127},
            {7 * hour - 1, 254},
            {7 * hour, 255},
            {12 * hour, 255},
            {22 * hour - 1, 255},
            {22 * hour, 255},
            {22 * hour + 2700, 63},
            {23 * hour - 1, 0},
            {23 * hour, 0},
            {24 * hour - 2, 0},
    };

    for (const Row &r : rows) {
        tick_at(r.time);
        INFO("time ", r.time);
        CHECK(globals()->dlight == r.light);
        CHECK(globals()->mdtime == r.time);
    }
}

TEST_CASE("the moon: the first day of its 28 is a new moon with no light, the fifteenth a full one, and between them "
          "it lights the night by its phase")
{
    BlankWorld w;
    struct Row {
        int day, light, new_moon, full_moon;
    };
    const Row rows[] = {
            {0, 0, 1, 0},   {1, 2, 0, 0},   {2, 3, 0, 0},   {7, 8, 0, 0},  {12, 13, 0, 0},
            {13, 14, 0, 0}, {14, 13, 0, 1}, {15, 12, 0, 0}, {20, 7, 0, 0}, {26, 1, 0, 0},
            {27, 0, 0, 0},  {28, 0, 1, 0},  {42, 13, 0, 1}, {56, 0, 1, 0}, {299, 8, 0, 0},
    };

    /* at night (two in the morning), the moon is all the light there is */
    for (const Row &r : rows) {
        tick_at(2 * MD_HOUR, r.day);
        INFO("day ", r.day);
        CHECK(globals()->dlight == r.light);
        CHECK(globals()->newmoon == r.new_moon);
        CHECK(globals()->fullmoon == r.full_moon);
    }
    /* by day the sun's light is the greater */
    tick_at(12 * MD_HOUR, 14);
    CHECK(globals()->dlight == 255);
    CHECK(globals()->fullmoon == 1);
    /* the moon's flags are put down again */
    globals()->newmoon = 3;
    globals()->fullmoon = 3;
    tick_at(12 * MD_HOUR, 3);
    CHECK(globals()->newmoon == 0);
    CHECK(globals()->fullmoon == 0);
}

TEST_CASE("the calendar: a day is over at the end of its 24 hours, and the 300th day starts the next year at day 1")
{
    BlankWorld w;

    globals()->mdyear = 5;
    globals()->mdtime = MD_DAY - 2;
    globals()->mdday = 10;
    game().global_tick.tick();
    CHECK(globals()->mdday == 10); /* one tick short */
    game().global_tick.tick();
    CHECK(globals()->mdday == 11);
    CHECK(globals()->mdtime == 0);
    CHECK(globals()->mdyear == 5);

    globals()->mdtime = MD_DAY - 1;
    globals()->mdday = 299;
    game().global_tick.tick();
    CHECK(globals()->mdyear == 6);
    CHECK(globals()->mdday == 1);

    globals()->mdday = 305; /* a day number beyond the year, however it came there */
    game().global_tick.tick();
    CHECK(globals()->mdyear == 7);
    CHECK(globals()->mdday == 1);
}

TEST_CASE("the daily jobs: rent is taken from every player's bank, once a day")
{
    BlankWorld w;
    Character player = make_player({.name = "Saver"});
    Character npc = make_npc({.name = "Npc", .x = ARENA_X + 2, .y = ARENA_Y});
    Item gem = carry_item(player, Carried::pack, 0, {.value = 16000}); /* rent 11 */

    Depot(player).add(gem);
    player->player.bank = 1000;
    tick_at(5 * MD_HOUR); /* an ordinary tick: no rent */
    CHECK(player->player.bank == 1000);
    globals()->mdtime = MD_DAY - 1;
    game().global_tick.tick();
    CHECK(player->player.bank == 1000 - 11);
    CHECK(player->depot_cost == 11);
    CHECK(npc->player.bank == 0);
}

TEST_CASE("the daily jobs: more than one unique item costs five luck, otherwise bad luck mends by two, and the gods' "
          "marks are lifted")
{
    BlankWorld w;
    struct Row {
        int luck, uniques, expected;
        bool active;
    };
    const Row rows[] = {
            {0, 2, -5, true},   {-3, 2, -8, true},  {5, 3, 0, true},     {-12, 0, -10, true},
            {-2, 1, 0, true},   {-1, 0, 0, true},   {0, 0, 0, true},     {4, 1, 4, true},
            {-7, 5, -7, false}, {-7, 0, -5, false}, {-12, 0, -10, true}, {-7, 2, -12, true},
    };
    int row = 0;
    std::vector<Character> players;

    for (int u = 0; u < 5; u++) {
        define_rare_weapon(280 + u);
    }

    for (const Row &r : rows) {
        Character c = make_player({.name = "Pl", .x = ARENA_X, .y = ARENA_Y + 2 * row++});

        c->luck = r.luck;
        c->flags |= CF_SHUTUP | CF_NODESC | CF_KICKED;
        for (int u = 0; u < r.uniques; u++) {
            Item it = carry_item(c, Carried::pack, u);

            it->temp = (decltype(it->temp))(280 + u); /* each one of the unique items */
        }
        c->used = r.active ? USE_ACTIVE : USE_NONACTIVE;
        players.push_back(c);
    }
    Character npc = make_npc({.name = "Npc", .x = ARENA_X + 6, .y = ARENA_Y});

    npc->luck = -4;
    npc->flags |= CF_SHUTUP;
    globals()->mdtime = MD_DAY - 1;
    game().global_tick.tick();
    for (size_t k = 0; k < players.size(); k++) {
        INFO("row ", k);
        CHECK(players[k]->luck == rows[k].expected);
        CHECK((players[k]->flags & (CF_SHUTUP | CF_NODESC | CF_KICKED)) == 0);
    }
    CHECK(npc->luck == -4); /* not a player */
    CHECK((npc->flags & CF_SHUTUP) != 0);
}

TEST_CASE("the daily jobs: a unique item in the hand, in the depot or worn counts like one in the backpack")
{
    BlankWorld w;
    Character c = make_player({.name = "Holder"});

    for (int temp : {280, 281, 525, 526}) {
        define_rare_weapon(temp);
    }
    carry_item(c, Carried::hand)->temp = 280;
    carry_item(c, Carried::worn, WN_HEAD)->temp = 281;
    c->luck = 0;
    globals()->mdtime = MD_DAY - 1;
    game().global_tick.tick();
    CHECK(c->luck == -5);

    c->luck = 0;
    c->player.bank = 1000000; /* the rent is paid from the bank, nothing is sold */
    c.hand().clear();
    c->worn[WN_HEAD] = 0;
    c->depot[3] = (unsigned)carry_item(c, Carried::pack, 0).nr();
    c->depot[4] = (unsigned)carry_item(c, Carried::pack, 1).nr();
    Item(c->depot[3])->temp = 525;
    Item(c->depot[4])->temp = 526;
    c->item[0] = c->item[1] = 0;
    globals()->mdtime = MD_DAY - 1;
    game().global_tick.tick();
    CHECK(c->luck == -5);
}

TEST_CASE("the world's tick: exactly a minute after the last reset is time for the next one")
{
    BlankWorld w;
    const int minute = TICKS * 60;

    define_monster(WOLF);
    define_monster(BEAR);
    Character wolf = spawn(WOLF, 0);
    Character bear = spawn(BEAR, 1);

    globals()->ticker = BEAR * minute;
    game().populator.tick();
    CHECK(bear->used == USE_EMPTY);
    CHECK(wolf->used == USE_ACTIVE);
    globals()->ticker = WOLF * minute; /* BEAR + 1 = WOLF: a minute to the tick */
    game().populator.tick();
    CHECK(wolf->used == USE_EMPTY);
}

TEST_CASE("the skills job: a skill the player has stays his own whatever the class has, and one exactly at the maximum "
          "is not cut")
{
    BlankWorld w;
    Character player = make_player({.name = "Player"});
    struct character &t = world.char_templates[FIXTURE_CHAR_TEMPLATE];

    player->skill[SK_SWORD][ST_BARE] = 9;
    t.skill[SK_SWORD][ST_BARE] = 5; /* only given to those who have none */
    t.skill[SK_SWORD][ST_MAX] = 9;  /* his value is the maximum: kept, and no points paid back */
    player->points = 100;
    game().populator.update_skills();
    CHECK(player->skill[SK_SWORD][ST_BARE] == 9);
    CHECK(player->points == 100);
}

TEST_CASE("removing: a loose lit item takes the light it gives now, lit or not, and what is on the map's edge row or "
          "column is left")
{
    BlankWorld w;
    Item on = make_item({.name = "lantern", .x = ARENA_X + 12, .y = ARENA_Y + 12});
    Item edge = make_item({.name = "pebble", .x = 0, .y = ARENA_Y});
    Item corner = make_item({.name = "pebble", .x = ARENA_X, .y = 0});

    on->light[0] = 10;
    on->light[1] = 40;
    on->active = 1;
    game().map.add_light(ARENA_X + 12, ARENA_Y + 12, 40);
    const int lit = Tile::at(ARENA_X + 12, ARENA_Y + 12)->light;

    CHECK(lit > 0);
    game().populator.remove();
    CHECK(on->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X + 12, ARENA_Y + 12)->light == 0);
    /* nothing is done to a tile outside the map's inner part, but the item is gone all the same */
    CHECK(edge->used == USE_EMPTY);
    CHECK(corner->used == USE_EMPTY);
}
