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
 * A character's values: what its bare values, worn items and spells come to
 * (Character::recompute, game/characters/stats.cpp), and what a tick gives
 * back or takes away: rest, effort, spells that go on or run out, water
 * (Character::regenerate, game/characters/character_rules.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "core/effects.h"
#include "core/numbers.h"
#include "Common/skill_table.h"
#include "app/game.h"
#include "game/actions/action.h"
#include "game/items/item_data.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* a player with 10 of everything and an ear */
struct Body {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann", .attrib = 10, .skill = 10, .hp = 100, .end = 100, .mana = 100}};
    Character c = me.c;

    Item wears(int slot)
    {
        return carry_item(c, Carried::worn, slot);
    }
    Item spell(int slot, int temp = SK_BLESS, const char *name = "Bless")
    {
        const unsigned kept = c->item[0];
        Item it = carry_item(c, Carried::pack, 0, {.name = name, .flags = IF_SPELL});
        c->item[0] = kept;
        it->temp = temp;
        it->active = 1000000;
        c->spell[slot] = (unsigned)it.nr();
        return it;
    }
    std::string heard()
    {
        return all_told(me.ear);
    }
};

/* the skill's share of the attributes, a fifth of its three */
int from_attributes(Character c, int sk)
{
    int sum = 0;

    for (int a : skill_table[sk].attrib) {
        sum += c->attrib[a][ST_TOTAL];
    }
    return sum / 5;
}

} // namespace

/* ---- the sums ---- */

TEST_CASE("values: attributes and pools are the bare value, the race's preset and what is worn or cast, within limits")
{
    Body b;
    Character c = b.c;
    Item worn = b.wears(MAXWORN - 1), spell = b.spell(MAXSPELL - 1);
    const struct {
        int bare, preset, worn, cast, attribute, pool;
    } rows[] = {{10, 0, 0, 0, 10, 10},       {10, 2, 3, 4, 19, 19},       {10, 0, -5, -4, 1, 10},
                {10, 0, -9, 0, 1, 10},       {10, 0, -20, 0, 1, 10},      {100, 50, 60, 39, 249, 249},
                {100, 50, 60, 40, 250, 250}, {100, 50, 60, 41, 250, 251}, {100, 50, 120, 120, 250, 390}};

    for (const auto &r : rows) {
        INFO(r.bare, "+", r.preset, "+", r.worn, "+", r.cast);
        for (int a = 0; a < MAXATTRIB; a++) {
            c->attrib[a][ST_BARE] = (unsigned char)r.bare;
            c->attrib[a][ST_PRESET] = (unsigned char)r.preset;
            worn->attrib[a][IB_WORN] = (signed char)r.worn;
            spell->attrib[a][IB_ACTIVE] = (signed char)r.cast;
            spell->attrib[a][IB_WORN] = 99; /* a spell gives its active values */
        }
        for (auto *pool : {&c->hp, &c->end, &c->mana}) {
            (*pool)[ST_BARE] = (unsigned short)r.bare;
            (*pool)[ST_PRESET] = (unsigned short)r.preset;
        }
        worn->hp[IB_WORN] = worn->end[IB_WORN] = worn->mana[IB_WORN] = (short)r.worn;
        spell->hp[IB_ACTIVE] = spell->end[IB_ACTIVE] = spell->mana[IB_ACTIVE] = (short)r.cast;
        c.recompute();
        for (int a = 0; a < MAXATTRIB; a++) {
            CHECK(c->attrib[a][ST_TOTAL] == r.attribute);
        }
        CHECK(c->hp[ST_TOTAL] == r.pool);
        CHECK(c->end[ST_TOTAL] == r.pool);
        CHECK(c->mana[ST_TOTAL] == r.pool);
    }

    for (auto *pool : {&c->hp, &c->end, &c->mana}) { /* no pool holds more than 999 */
        (*pool)[ST_BARE] = 990;
        (*pool)[ST_PRESET] = 0;
    }
    for (auto [extra, total] : {std::pair{8, 998}, {9, 999}, {10, 999}}) {
        worn->hp[IB_WORN] = worn->end[IB_WORN] = worn->mana[IB_WORN] = (short)extra;
        spell->hp[IB_ACTIVE] = spell->end[IB_ACTIVE] = spell->mana[IB_ACTIVE] = 0;
        c.recompute();
        CHECK(c->hp[ST_TOTAL] == total);
        CHECK(c->end[ST_TOTAL] == total);
        CHECK(c->mana[ST_TOTAL] == total);
    }
}

TEST_CASE("values: a skill counts a fifth of its three attributes on top, from 1 to 250")
{
    Body b;
    Character c = b.c;
    Item worn = b.wears(0), spell = b.spell(0);

    for (int a = 0; a < MAXATTRIB; a++) {
        c->attrib[a][ST_BARE] = (unsigned char)(10 + 17 * a);
    }
    for (int k = 0; k < MAXSKILL; k++) {
        c->skill[k][ST_BARE] = (unsigned char)k;
        c->skill[k][ST_PRESET] = 2;
        worn->skill[k][IB_WORN] = 3;
        spell->skill[k][IB_ACTIVE] = 4;
    }
    c.recompute();
    for (int k = 0; k < MAXSKILL; k++) {
        INFO("skill ", k);
        CHECK(from_attributes(c, k) > 0);
        CHECK(c->skill[k][ST_TOTAL] == k + 9 + from_attributes(c, k));
    }
    for (auto [worn_gives, total] : {std::pair{-100, 1}, {120, 250}}) {
        for (int k = 0; k < MAXSKILL; k++) {
            c->skill[k][ST_BARE] = worn_gives > 0 ? 150 : 5;
            worn->skill[k][IB_WORN] = (signed char)worn_gives;
        }
        c.recompute();
        for (int k = 0; k < MAXSKILL; k++) {
            CHECK(c->skill[k][ST_TOTAL] == total);
        }
    }
}

TEST_CASE("values: an item that is switched on gives its other set of values")
{
    Body b;
    Character c = b.c;
    Item it = b.wears(3);
    const int skill = 5;

    it->attrib[2][IB_WORN] = 1;
    it->attrib[2][IB_ACTIVE] = 10;
    it->hp[IB_WORN] = it->end[IB_WORN] = it->mana[IB_WORN] = 2;
    it->hp[IB_ACTIVE] = it->end[IB_ACTIVE] = it->mana[IB_ACTIVE] = 20;
    it->skill[skill][IB_WORN] = 3;
    it->skill[skill][IB_ACTIVE] = 30;
    it->armor[0] = 4;
    it->armor[1] = 40;
    it->weapon[0] = 5;
    it->weapon[1] = 50;
    it->gethit_dam[0] = 6;
    it->gethit_dam[1] = 60;
    it->light[0] = 7;
    it->light[1] = 70;
    for (int times : {1, 10}) {
        INFO("times ", times);
        it->active = times == 10;
        c.recompute();
        CHECK(c->attrib[2][ST_TOTAL] == 10 + times);
        CHECK(c->hp[ST_TOTAL] == 100 + 2 * times);
        CHECK(c->end[ST_TOTAL] == 100 + 2 * times);
        CHECK(c->mana[ST_TOTAL] == 100 + 2 * times);
        CHECK(c->skill[skill][ST_TOTAL] == 10 + 3 * times + from_attributes(c, skill));
        CHECK(c->armor == 4 * times);
        CHECK(c->weapon == 5 * times);
        CHECK(c->gethit_dam == 6 * times);
        CHECK(c->light == 7 * times);
    }
}

TEST_CASE("values: armor and thorns add up; of the weapons only the best counts, and spells add to it")
{
    Body b;
    Character c = b.c;
    Item one = b.wears(0), two = b.wears(1), spell = b.spell(0);

    one->armor[0] = 10;
    two->armor[0] = 20;
    spell->armor[1] = 5;
    spell->armor[0] = 99;
    c->armor_bonus = 3;
    one->gethit_dam[0] = 1;
    two->gethit_dam[0] = 2;
    c->gethit_bonus = 4;
    one->weapon[0] = 30;
    two->weapon[0] = 20;
    spell->weapon[1] = 7;
    c->weapon_bonus = 2;
    c.recompute();
    CHECK(c->armor == 38);
    CHECK(c->gethit_dam == 7);
    CHECK(c->weapon == 39);

    one->armor[0] = -100; /* never below nothing, nor above 250 */
    one->gethit_dam[0] = -100;
    spell->weapon[1] = -100;
    c.recompute();
    CHECK(c->armor == 0);
    CHECK(c->gethit_dam == 0);
    CHECK(c->weapon == 0);
    c->armor_bonus = 127;
    one->armor[0] = two->armor[0] = 100;
    one->gethit_dam[0] = two->gethit_dam[0] = 62; /* 128 with the bonus: one more than the record holds */
    spell->weapon[1] = 125;
    one->weapon[0] = 125;
    c.recompute();
    CHECK(c->armor == 250);
    CHECK(c->gethit_dam == 127);
    CHECK(c->weapon == 250);
}

TEST_CASE("values: of the lights the brightest counts, and what darkens takes from it; the tiles around follow")
{
    Body b;
    Character c = b.c;
    Item one = b.wears(0), two = b.wears(1), spell = b.spell(0);
    auto here = [&] {
        return (int)Tile::at(c->x, c->y)->light;
    };

    c.recompute();
    const int dark = here();
    one->light[0] = 40;
    two->light[0] = 60;
    spell->light[1] = 50;
    spell->light[0] = 200;
    c.recompute();
    CHECK(c->light == 60);
    CHECK(here() == dark + 60);
    spell->light[1] = 80;
    c.recompute();
    CHECK(c->light == 80);
    CHECK(here() == dark + 80);
    one->light[0] = -10;
    c.recompute();
    CHECK(c->light == 70);
    spell->light[1] = -20;
    c.recompute();
    CHECK(c->light == 30);
    CHECK(here() == dark + 30);
    one->light[1] = -25; /* switched on it darkens as much as it says for that */
    one->active = 1;
    c.recompute();
    CHECK(c->light == 15);
    one->active = 0;
    one->light[0] = -100;
    c.recompute();
    CHECK(c->light == 0);
    CHECK(here() == dark);
    c->light_bonus = 0;

    two->light[0] = 200; /* one who is not on the map lights nothing */
    one->light[0] = 0;
    spell->light[1] = 0;
    game().map.remove(c);
    c.recompute();
    CHECK(c->light == 200);
    CHECK(here() == dark);
}

TEST_CASE("values: without magic worn things give only what is solid, and spells nothing")
{
    Body b;
    Character c = b.c;
    Item it = b.wears(0), spell = b.spell(0);

    it->attrib[0][IB_WORN] = it->hp[IB_WORN] = it->end[IB_WORN] = it->mana[IB_WORN] = it->skill[5][IB_WORN] = 20;
    it->armor[0] = 11;
    it->weapon[0] = 12;
    spell->attrib[0][IB_ACTIVE] = 5;
    spell->armor[1] = 6;
    for (bool magic : {true, false}) {
        INFO("magic ", magic);
        c->flags &= ~(unsigned long long)CF_NOMAGIC;
        Tile::at(c->x, c->y)->flags = magic ? 0 : MF_NOMAGIC;
        c.recompute();
        CHECK(c.has(CF_NOMAGIC) == !magic);
        CHECK(c->attrib[0][ST_TOTAL] == (magic ? 35 : 10));
        CHECK(c->hp[ST_TOTAL] == (magic ? 120 : 100));
        CHECK(c->end[ST_TOTAL] == (magic ? 120 : 100));
        CHECK(c->mana[ST_TOTAL] == (magic ? 120 : 100));
        CHECK(c->skill[5][ST_TOTAL] == (magic ? 30 : 10) + from_attributes(c, 5));
        CHECK(c->armor == (magic ? 17 : 11));
        CHECK(c->weapon == 12);
    }
    CHECK(c->spell[0] == 0); /* gone for good */
    CHECK(b.heard() == "You feel your magic fail.\n");
    Tile::at(c->x, c->y)->flags = 0;
    c.recompute();
    CHECK(b.heard() == "You feel your magic return.\n");
    CHECK_FALSE(c.has(CF_NOMAGIC));
    c.recompute();
    CHECK(b.heard().empty());
}

TEST_CASE("values: where there is no magic an amulet of the sun keeps it")
{
    for (int temp : {IT_SUN_AMULET, IT_BLACKSUN_AMULET}) {
        Body b;
        b.wears(WN_NECK)->temp = temp;
        Tile::at(b.c->x, b.c->y)->flags = MF_NOMAGIC;
        b.c.recompute();
        CHECK_FALSE(b.c.has(CF_NOMAGIC));
    }
}

TEST_CASE("values: what spells do besides: stun, the other look, and pools that do not fill again")
{
    Body b;
    Character c = b.c;

    for (int temp : {SK_STUN, SK_WARCRY_STUN, SK_BLESS}) {
        Item it = b.spell(4, temp);
        c.recompute();
        CHECK(c->stunned == (temp != SK_BLESS));
        it->used = USE_EMPTY;
        c->spell[4] = 0;
        c.recompute();
        CHECK(c->stunned == 0);
    }
    Item it = b.spell(4);
    it->sprite_override = 1234;
    it->hp[IB_WORN] = -1;
    c.recompute();
    CHECK(c->sprite_override == 1234);
    CHECK(c.has(CF_NOHPREG));
    CHECK_FALSE(c.has(CF_NOENDREG));
    CHECK_FALSE(c.has(CF_NOMANAREG));
    it->hp[IB_WORN] = it->sprite_override = 0;
    it->end[IB_WORN] = -1;
    c.recompute();
    CHECK(c->sprite_override == 0);
    CHECK_FALSE(c.has(CF_NOHPREG));
    CHECK(c.has(CF_NOENDREG));
    it->end[IB_WORN] = 0;
    it->mana[IB_WORN] = -1;
    c.recompute();
    CHECK_FALSE(c.has(CF_NOENDREG));
    CHECK(c.has(CF_NOMANAREG));
}

TEST_CASE("values: a player with all four infravision spells sees in the dark, until one of them ends")
{
    const int four[] = {IT_INFRA_GREEN, IT_INFRA_RED, IT_INFRA_BLUE, IT_INFRA_BROWN};

    for (int missing = 0; missing < 4; missing++) {
        INFO("without number ", missing);
        Body b;
        Character c = b.c;
        for (int n = 0; n < 4; n++) {
            b.spell(n, four[n]);
        }
        const unsigned that = c->spell[missing];
        c->spell[missing] = 0;
        c.recompute();
        CHECK_FALSE(c.has(CF_INFRARED));
        CHECK(b.heard().empty());
        c->spell[missing] = that;
        c.recompute();
        CHECK(c.has(CF_INFRARED));
        CHECK(b.heard() == "You can see in the dark!\n");
        c.recompute();
        CHECK(b.heard().empty());
        c->spell[missing] = 0;
        c.recompute();
        CHECK_FALSE(c.has(CF_INFRARED));
        CHECK(b.heard() == "You can no longer see in the dark!\n");
        c->flags |= CF_INFRARED | CF_GOD; /* a god sees anyway */
        c.recompute();
        CHECK(c.has(CF_INFRARED));
    }
}

TEST_CASE("values: the pace by agility and strength, faster in haste and slower when slow")
{
    Body b;
    Character c = b.c;
    const struct {
        int agility, strength, mode, bonus, speed;
    } rows[] = {{10, 10, 0, 0, 8}, {10, 10, 1, 0, 6},  {10, 10, 2, 0, 4},   {25, 24, 0, 0, 8},    {25, 25, 0, 0, 7},
                {25, 24, 2, 0, 4}, {25, 25, 2, 0, 3},  {25, 24, 1, 0, 6},   {25, 25, 1, 0, 5},    {50, 100, 1, 0, 3},
                {10, 10, 1, 2, 4}, {10, 10, 1, -3, 9}, {250, 250, 2, 0, 0}, {10, 10, 0, -30, 19}, {10, 10, 3, 0, 10}};

    for (const auto &r : rows) {
        INFO("agility ", r.agility, " strength ", r.strength, " mode ", r.mode, " bonus ", r.bonus);
        c->attrib[AT_AGIL][ST_BARE] = (unsigned char)r.agility;
        c->attrib[AT_STREN][ST_BARE] = (unsigned char)r.strength;
        c->mode = (unsigned char)r.mode;
        c->speed_mod = (signed char)r.bonus;
        c.recompute();
        CHECK(c->speed == r.speed);
    }
}

TEST_CASE("values: nobody has more hitpoints, endurance or mana left than he can have")
{
    Body b;
    Character c = b.c;

    c->a_hp = c->a_end = c->a_mana = 99999;
    c.recompute();
    CHECK(c->a_hp == 99999);
    c->hp[ST_BARE] = 50;
    c->end[ST_BARE] = 60;
    c->mana[ST_BARE] = 70;
    c.recompute();
    CHECK(c->a_hp == 50000);
    CHECK(c->a_end == 60000);
    CHECK(c->a_mana == 70000);
}

/* ---- a tick of living ---- */

namespace {

/* a body that lost half of everything, and what one tick gives back or takes */
struct Living : Body {
    int hp = 0, end = 0, mana = 0;

    Living()
    {
        for (int sk : {SK_REST, SK_REGEN, SK_MEDIT}) {
            c->skill[sk][ST_BARE] = 0;
        }
        c->status = 1;
        c->mode = 1;
    }
    /* the skill, exactly this much of it */
    void skilled(int sk, int total)
    {
        c->skill[sk][ST_BARE] = 1;
        c->skill[sk][ST_TOTAL] = (unsigned char)total;
    }
    void tick_once()
    {
        c->a_hp = c->a_end = c->a_mana = 50000;
        c.regenerate();
        hp = c->a_hp - 50000;
        end = c->a_end - 50000;
        mana = c->a_mana - 50000;
    }
    bool gained(int h, int e, int m)
    {
        tick_once();
        CHECK(hp == h);
        CHECK(end == e);
        CHECK(mana == m);
        return hp == h && end == e && mana == m;
    }
};

} // namespace

TEST_CASE("living: standing still gives hitpoints and endurance back, more with the skills, and mana only with one")
{
    Living b;

    for (int status = 0; status < 8; status++) {
        INFO("status ", status);
        b.c->status = (short)status;
        CHECK(b.gained(40, 80, 0));
    }
    b.skilled(SK_REST, 60);
    CHECK(b.gained(40, 120, 0));
    b.skilled(SK_REGEN, 90);
    CHECK(b.gained(100, 120, 0));
    b.skilled(SK_MEDIT, 30);
    CHECK(b.gained(100, 120, 40));
}

TEST_CASE("living: a player gains double under a full moon and half under a new one or in Mayhem; monsters always the "
          "same")
{
    Living b;

    b.skilled(SK_MEDIT, 30);
    globals()->newmoon = 1;
    CHECK(b.gained(20, 40, 20));
    globals()->newmoon = 0;
    globals()->flags |= GF_MAYHEM;
    CHECK(b.gained(20, 40, 20));
    globals()->fullmoon = 1;
    CHECK(b.gained(80, 160, 80));
    b.c->flags &= ~(unsigned long long)CF_PLAYER;
    CHECK(b.gained(40, 80, 40));
}

TEST_CASE("living: a pool that is held back does not fill; stunned nothing does, and stone does not live at all")
{
    Living b;

    b.skilled(SK_MEDIT, 30);
    b.c->flags |= CF_NOHPREG;
    CHECK(b.gained(0, 80, 40));
    b.c->flags = (b.c->flags & ~(unsigned long long)CF_NOHPREG) | CF_NOENDREG;
    CHECK(b.gained(40, 0, 40));
    b.c->flags = (b.c->flags & ~(unsigned long long)CF_NOENDREG) | CF_NOMANAREG;
    CHECK(b.gained(40, 80, 0));
    b.c->flags &= ~(unsigned long long)CF_NOMANAREG;
    b.c->stunned = 1;
    CHECK(b.gained(0, 0, 0));
    b.c->stunned = 0;

    Item spell = b.spell(0);
    b.c->flags |= CF_STONED;
    CHECK(b.gained(0, 0, 0));
    CHECK(spell->active == 1000000u); /* his spells wait too */
}

TEST_CASE("living: moving costs endurance in haste and gives some back when slow; fighting costs more")
{
    Living b;
    /* the first frame of every walk and turn */
    const int moves[] = {16,  24,  32,  40,  48,  60,  72,  84,  96,  100, 104, 108,
                         112, 116, 120, 124, 128, 132, 136, 140, 144, 148, 152, 156};

    for (int status : moves) {
        INFO("status ", status);
        b.c->status = (short)status;
        for (auto [mode, end] : {std::pair{0, 25}, {1, 0}, {2, -25}}) {
            INFO("mode ", mode);
            b.c->mode = (unsigned char)mode;
            CHECK(b.gained(0, end, 0));
        }
        b.c->mode = 0;
        b.c->flags |= CF_NOENDREG;
        CHECK(b.gained(0, 0, 0));
        b.c->flags &= ~(unsigned long long)CF_NOENDREG;
    }
    for (int status : {160, 168, 176, 184}) {
        for (int act = ACT_ATTACK; act <= ACT_SKILL; act++) {
            INFO("status ", status, " action ", act);
            const bool attack = act == ACT_ATTACK || act == ACT_ATTACK_SURROUND || act == ACT_ATTACK_OTHER;
            b.c->status = (short)status;
            b.c->status2 = (short)act;
            for (int mode = 0; mode < 3; mode++) {
                INFO("mode ", mode);
                const int fight[] = {0, -12, -50}, other[] = {25, 0, -25};
                b.c->mode = (unsigned char)mode;
                CHECK(b.gained(0, attack ? fight[mode] : other[mode], 0));
            }
        }
    }
}

TEST_CASE("living: a frame that is none gives and takes nothing, and is complained about")
{
    Living b;

    b.c->status = 250;
    bool nothing = false;
    const std::string said = capture_stderr([&] { nothing = b.gained(0, 0, 0); });
    CHECK(nothing);
    CHECK(has(said, "do_regenerate(): status 250 is no motion"));
}

TEST_CASE("living: the undead gain more, and an ankh gives half of each skill again whatever its wearer does")
{
    Living b;

    b.c->flags |= CF_UNDEAD;
    CHECK(b.gained(690, 80, 0));
    b.c->flags &= ~(unsigned long long)CF_UNDEAD;

    b.c->status = 16;
    b.wears(WN_NECK)->temp = IT_ANKHAMULET;
    CHECK(b.gained(0, 0, 0));
    b.skilled(SK_REST, 60);
    b.skilled(SK_REGEN, 90);
    b.skilled(SK_MEDIT, 30);
    CHECK(b.gained(30, 20, 10));
}

TEST_CASE("living: no pool fills beyond its size; who lacks a tenth of hitpoints or mana stays awake")
{
    Living b;
    Character c = b.c;

    b.skilled(SK_MEDIT, 30);
    c->a_hp = c->a_end = c->a_mana = 99990;
    c.regenerate();
    CHECK(c->a_hp == 100000);
    CHECK(c->a_end == 100000);
    CHECK(c->a_mana == 100000);

    const struct {
        int hp, mana;
        bool awake;
    } rows[] = {{90000, 90000, false},
                {89900, 90000, true},
                {90000, 89900, true},
                {90000, 89960, false},
                {90000, 89959, true}}; /* a tick gives 40 mana */
    for (const auto &r : rows) {
        INFO("hitpoints ", r.hp, " mana ", r.mana);
        c->a_hp = r.hp;
        c->a_mana = r.mana;
        c->any.awake = 0;
        c.regenerate();
        CHECK(c->any.awake == (r.awake ? minutes(1) : 0));
    }
    c->status = 16; /* only while it comes back by itself */
    c->a_hp = c->a_mana = 1000;
    c->any.awake = 0;
    c.regenerate();
    CHECK(c->any.awake == 0);
}

TEST_CASE("living: with hardly any endurance left he slows down, and is told once")
{
    Living b;
    Character c = b.c;

    c->status = 16;
    c->a_end = 1500;
    c.regenerate();
    CHECK(c->mode == 1);
    c->a_end = 1499;
    c->flags &= ~CF_UPDATE;
    c.regenerate();
    CHECK(c->mode == 0);
    CHECK(c.has(CF_UPDATE));
    CHECK(b.heard() == "You're exhausted.\n");
    c->a_end = 1000;
    c.regenerate();
    CHECK(b.heard().empty());
}

TEST_CASE("living: the time until he can try to flee again runs down to nothing")
{
    Living b;

    b.c->escape_timer = 2;
    b.c.regenerate();
    CHECK(b.c->escape_timer == 1);
    b.c.regenerate();
    b.c.regenerate();
    CHECK(b.c->escape_timer == 0);
}

TEST_CASE("spells: one that lasts takes from its bearer each tick, and ends when his endurance or mana does")
{
    Living b;
    Character c = b.c;
    Item it = b.spell(3, SK_BLESS, "Curse");

    c->status = 16;
    it->flags |= IF_PERMSPELL;
    it->hp[IB_WORN] = -100;
    it->end[IB_WORN] = -200;
    it->mana[IB_WORN] = -300;
    CHECK(b.gained(-100, -200, -300));
    CHECK(it->active == 1000000u);
    it->hp[IB_WORN] = it->end[IB_WORN] = it->mana[IB_WORN] = -1; /* this only stops them from filling */
    CHECK(b.gained(0, 0, 0));

    for (bool mana : {false, true}) {
        INFO("mana ", mana);
        Item drain = b.spell(5, SK_BLESS, "Drain");
        drain->flags |= IF_PERMSPELL;
        (mana ? drain->mana : drain->end)[IB_WORN] = -100;
        (mana ? c->a_mana : c->a_end) = 600;
        c->mode = 0;
        c->flags |= CF_NOENDREG;
        c.regenerate();
        CHECK(drain->used == USE_ACTIVE);
        CHECK((mana ? c->a_mana : c->a_end) == 500);
        c->flags &= ~CF_UPDATE;
        c.regenerate();
        CHECK((mana ? c->a_mana : c->a_end) == 500);
        CHECK(drain->used == USE_EMPTY);
        CHECK(c->spell[5] == 0);
        CHECK(c.has(CF_UPDATE));
        CHECK(b.heard() == "Drain ran out.\n");
    }
}

TEST_CASE("spells: one that takes his last hitpoints kills him, and all around hear by what")
{
    Living b;
    Character c = b.c;
    ClientPlayer other({.name = "Bob", .x = ARENA_X + 2, .y = ARENA_Y}, MAXPLAYER - 2);
    Item it = b.spell(0, SK_BLESS, "Fire");

    c->temple_x = c->temple_y = 700;
    c->status = 16;
    it->flags |= IF_PERMSPELL;
    it->hp[IB_WORN] = -100;
    c->a_hp = 600;
    c.regenerate();
    CHECK(c->a_hp == 500);
    CHECK(c->x == ARENA_X);
    c.regenerate();
    CHECK(has(b.heard(), "The Fire killed you!\n"));
    CHECK(has(all_told(other.ear), "The Fire killed Ann.\n"));
    CHECK(c->x == 700); /* he lives again at his temple */
}

TEST_CASE("spells: any other runs out by itself; half a minute before, its bearer is warned")
{
    Living b;
    Item it = b.spell(MAXSPELL - 1, SK_BLESS, "Bless");

    it->active = seconds(30) + 2;
    b.c.regenerate();
    CHECK(b.heard().empty());
    b.c.regenerate();
    CHECK(b.heard() == "Bless is about to run out.\n");
    b.c.regenerate();
    CHECK(b.heard().empty());
    it->active = 2;
    b.c.regenerate();
    CHECK(it->active == 1u);
    CHECK(it->used == USE_ACTIVE);
    b.c->flags &= ~CF_UPDATE;
    b.c.regenerate();
    CHECK(b.heard() == "Bless ran out.\n");
    CHECK(it->used == USE_EMPTY);
    CHECK(b.c->spell[MAXSPELL - 1] == 0);
    CHECK(b.c.has(CF_UPDATE));
}

TEST_CASE("spells: a companion tells its master, by name, that a good spell of its own runs out")
{
    Living b;
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 2, .y = ARENA_Y});

    for (int temp : {SK_BLESS, SK_PROTECT, SK_ENHANCE, SK_LIGHT}) {
        for (bool companion : {true, false}) {
            for (bool master : {true, false}) {
                INFO("spell ", temp, " companion ", companion, " master ", master);
                Item it = carry_item(ghost, Carried::pack, 0, {.name = "Glow"});
                ghost->item[0] = 0;
                it->temp = temp;
                it->active = seconds(30) + 1;
                ghost->spell[0] = (unsigned)it.nr();
                ghost->temp = companion ? CT_COMPANION : FIXTURE_CHAR_TEMPLATE;
                ghost->npc_state.master = master ? b.c.nr() : 0;
                ghost.regenerate();
                CHECK(b.heard() == (companion && master && temp != SK_LIGHT
                                            ? "Ghost: \"My spell Glow is running out, Ann.\"\n"
                                            : ""));
            }
        }
    }
}

TEST_CASE("spells: a companion whose master is no player keeps it to itself")
{
    Living b;
    Character master = make_npc({.name = "Lich", .x = ARENA_X + 4, .y = ARENA_Y});
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 2, .y = ARENA_Y});
    Item it = carry_item(ghost, Carried::pack, 0, {.name = "Glow"});

    ghost->item[0] = 0;
    it->temp = SK_BLESS;
    ghost->spell[0] = (unsigned)it.nr();
    ghost->temp = CT_COMPANION;
    for (int nr : {master.nr(), b.c.nr()}) {
        it->active = seconds(30) + 1;
        ghost->npc_state.master = nr;
        ghost.regenerate();
        CHECK(b.heard().empty() == (nr == master.nr()));
    }
}

TEST_CASE("spells: a magic shield weakens as its time goes")
{
    Living b;
    Item it = b.spell(0, SK_MSHIELD, "Magic Shield");

    it->active = 10 * 1024 + 1;
    it->armor[1] = 11;
    b.c->flags &= ~CF_UPDATE;
    b.c.regenerate();
    CHECK(it->armor[1] == 11);
    CHECK(it->power == 40u);
    CHECK_FALSE(b.c.has(CF_UPDATE));
    b.c.regenerate();
    CHECK(it->armor[1] == 10);
    CHECK(it->power == 39u);
    CHECK(b.c.has(CF_UPDATE));
}

TEST_CASE("spells: a recall takes him away when its time is over, and he stops what he was doing")
{
    for (bool unseen : {false, true}) {
        INFO("unseen ", unseen);
        Living b;
        Character c = b.c;
        Item it = b.spell(0, SK_RECALL, "Recall");

        RecallData(it).set_x(700);
        RecallData(it).set_y(710);
        it->active = 1;
        c->flags |= unseen ? CF_INVISIBLE : 0;
        c->status = 17;
        c->attack_cn = 5;
        c->skill_nr = c->use_nr = c->misc_action = 6;
        c.walk_to(6, 6);
        c->dir = DX_LEFT;
        c.regenerate();
        CHECK(c->x == 700);
        CHECK(c->y == 710);
        CHECK(c->status == 0);
        CHECK(c->attack_cn == 0);
        CHECK(c->skill_nr == 0);
        CHECK_FALSE(c.is_walking());
        CHECK(c->use_nr == 0);
        CHECK(c->misc_action == 0);
        CHECK(c->dir == DX_DOWN);
        CHECK(c->spell[0] == 0);
        CHECK(it->used == USE_EMPTY);
        CHECK_FALSE(has(b.heard(), "ran out"));
        CHECK(effects_of(FX_TELEPORTMIST) == (unseen ? 0 : 2)); /* where he left and where he came */
        CHECK(effects_of(FX_SPELLVISUAL) == (unseen ? 0 : 1));
    }
}

TEST_CASE("under water: a player loses what resting gives and more, without a blue pill he drowns; a monster does not")
{
    Living b;
    Character c = b.c;

    Tile::at(c->x, c->y)->flags = MF_UWATER;
    c->temple_x = c->temple_y = 700;
    b.skilled(SK_REGEN, 90);
    CHECK(b.gained(-250, 80, 0));
    c->status = 16;
    CHECK(b.gained(-250, 0, 0));
    Item pill = b.spell(0, IT_BLUEPILL, "Blue Pill");
    CHECK(b.gained(0, 0, 0));
    pill->used = USE_EMPTY;
    c->spell[0] = 0;
    c->flags &= ~(unsigned long long)CF_PLAYER;
    CHECK(b.gained(0, 0, 0));
    c->flags |= CF_PLAYER;
    c->a_hp = 750;
    c.regenerate();
    CHECK(c->x == ARENA_X);
    c.regenerate();
    CHECK(c->x == 700); /* drowned */
}
