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
 * What a character's points buy (game/characters/stat.cpp,
 * Common/raise_cost.h): the cost of one more in a value, when raising and
 * lowering is possible and what it does; and how immunity weakens a spell.
 * What the client may ask to raise is in test_client_commands.cpp, the
 * ranks are in test_admin.cpp.
 */
#include "testutil.h"

#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "Common/raise_cost.h"
#include "game/skills/spell_steps.h"

#include "fixture.h"

TEST_CASE("costs: with the cube of the value for attributes and skills, with the value for the pools")
{
    const struct {
        int value, difficulty, attrib, hp, end, mana, skill;
    } rows[] = {{0, 3, 0, 0, 0, 0, 0},         {1, 1, 0, 1, 0, 1, 1},
                {2, 3, 1, 6, 3, 6, 2},         {3, 3, 4, 9, 4, 9, 3}, /* rounded down */
                {6, 1, 10, 6, 3, 6, 6},                               /* a skill costs its value at least */
                {7, 1, 17, 7, 3, 7, 8},        {10, 1, 50, 10, 5, 10, 25},
                {10, 4, 200, 40, 20, 40, 100}, {129, 4, 429337, 516, 258, 516, 214668}};

    for (const auto &r : rows) {
        INFO("value ", r.value, " difficulty ", r.difficulty);
        CHECK(RaiseCost::attrib(r.value, r.difficulty) == r.attrib);
        CHECK(RaiseCost::hp(r.value, r.difficulty) == r.hp);
        CHECK(RaiseCost::end(r.value, r.difficulty) == r.end);
        CHECK(RaiseCost::mana(r.value, r.difficulty) == r.mana);
        CHECK(RaiseCost::skill(r.value, r.difficulty) == r.skill);
    }
}

TEST_CASE("immunity: half of it is taken from a spell's power, which stays at 1 at least")
{
    const struct {
        int power, immunity, left;
    } rows[] = {{100, 0, 100}, {100, 1, 100}, {100, 2, 99}, {100, 199, 1}, {100, 200, 1}, {100, 250, 1}, {0, 0, 1}};

    for (const auto &r : rows) {
        INFO("power ", r.power, " immunity ", r.immunity);
        CHECK(spell_immunity(r.power, r.immunity) == r.left);
    }
}

namespace {

/* one value of a character: its parts and how it is raised */
struct Value {
    const char *name;
    std::function<void(int bare, int most, int difficulty)> set;
    std::function<int()> bare;
    std::function<bool()> raise;
    int (*cost)(int value, int difficulty);
};

template <class T> std::function<void(int, int, int)> setter(T *parts)
{
    return [parts](int bare, int most, int difficulty) {
        parts[ST_BARE] = (T)bare;
        parts[ST_MAX] = (T)most;
        parts[ST_DIFFICULTY] = (T)difficulty;
    };
}

std::vector<Value> values_of(Character c)
{
    struct character &r = c.rec();

    return {{"the first attribute", setter(r.attrib[0]), [&r] { return (int)r.attrib[0][ST_BARE]; },
             [c] { return c.as_played().raise_attrib(0); }, RaiseCost::attrib},
            {"the last attribute", setter(r.attrib[MAXATTRIB - 1]),
             [&r] { return (int)r.attrib[MAXATTRIB - 1][ST_BARE]; },
             [c] { return c.as_played().raise_attrib(MAXATTRIB - 1); }, RaiseCost::attrib},
            {"hitpoints", setter(r.hp), [&r] { return (int)r.hp[ST_BARE]; }, [c] { return c.as_played().raise_hp(); },
             RaiseCost::hp},
            {"endurance", setter(r.end), [&r] { return (int)r.end[ST_BARE]; },
             [c] { return c.as_played().raise_end(); }, RaiseCost::end},
            {"mana", setter(r.mana), [&r] { return (int)r.mana[ST_BARE]; }, [c] { return c.as_played().raise_mana(); },
             RaiseCost::mana},
            {"the first skill", setter(r.skill[0]), [&r] { return (int)r.skill[0][ST_BARE]; },
             [c] { return c.as_played().raise_skill(0); }, RaiseCost::skill},
            {"the last skill", setter(r.skill[MAXSKILL - 1]), [&r] { return (int)r.skill[MAXSKILL - 1][ST_BARE]; },
             [c] { return c.as_played().raise_skill(MAXSKILL - 1); }, RaiseCost::skill}};
}

} // namespace

TEST_CASE("raising: a value one has, below its most, for its cost in points; else nothing changes")
{
    BlankWorld w;
    Character c = make_player({});

    c->points_tot = 1000;
    for (const Value &v : values_of(c)) {
        for (int difficulty : {2, 3}) {
            const int cost = v.cost(40, difficulty);
            const struct {
                const char *what;
                int bare, most, points;
                bool can;
            } rows[] = {{"exactly enough", 40, 41, cost, true},     {"more than enough", 40, 60, cost + 5, true},
                        {"a point short", 40, 41, cost - 1, false}, {"at its most", 40, 40, cost, false},
                        {"above its most", 40, 39, cost, false},    {"one he does not have", 0, 41, cost, false}};
            for (const auto &r : rows) {
                INFO(v.name, ", difficulty ", difficulty, ": ", r.what);
                v.set(r.bare, r.most, difficulty);
                c->points = r.points;
                c->flags &= ~(unsigned long long)CF_UPDATE;
                CHECK(v.raise() == r.can);
                CHECK(v.bare() == r.bare + (r.can ? 1 : 0));
                CHECK(c->points == r.points - (r.can ? cost : 0));
                CHECK(c.has(CF_UPDATE) == r.can);
                CHECK(c->points_tot == 1000); /* what he ever earned stays */
            }
        }
    }
}

TEST_CASE("lowering: hitpoints and mana above ten go down by one, and what it once cost leaves the experience")
{
    BlankWorld w;
    Character c = make_player({});

    for (bool mana : {false, true}) {
        unsigned short *parts = mana ? c->mana : c->hp;
        for (int bare : {0, 10, 11, 100}) {
            for (int difficulty : {1, 3}) {
                INFO("of ", mana ? "mana " : "hitpoints ", bare, " difficulty ", difficulty);
                const bool can = bare >= 11;
                parts[ST_BARE] = (unsigned short)bare;
                parts[ST_DIFFICULTY] = (unsigned short)difficulty;
                c->points = 50;
                c->points_tot = 1000;
                c->flags &= ~(unsigned long long)CF_UPDATE;
                CHECK((mana ? c.as_player().lower_mana() : c.as_player().lower_hp()) == can);
                CHECK(parts[ST_BARE] == bare - (can ? 1 : 0));
                CHECK(c->points_tot == 1000 - (can ? (bare - 1) * difficulty : 0));
                CHECK(c->points == 50); /* and does not come back to spend */
                CHECK(c.has(CF_UPDATE) == can);
            }
        }
    }
}
