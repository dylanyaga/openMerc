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
 * Fighting (game/characters/combat.cpp): the hit chance by the difference of
 * the fighters' skills, damage and its bonus, who may attack whom, what a
 * blow does to the one hit, experience and ranks, fleeing and enemy lists.
 * Every case builds its fighters on a blank world.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "game/characters/character_rules.h"
#include "game/npc/driver.h"
#include "core/helper.h"

#include "fixture.h"

namespace {

constexpr int HUGE_HP = 2000000000;

/* two NPCs side by side that are fighting: the defender faces the attacker and attacks back, so no bonus either way
   except the skills'; the defender has more hit points than any test will take from it */
struct Duel {
    Character a, d;

    Duel(int skill_a, int skill_d)
    {
        a = make_npc({.name = "Attacker", .skill = skill_a, .x = ARENA_X, .y = ARENA_Y});
        d = make_npc({.name = "Defender", .skill = skill_d, .x = ARENA_X + 1, .y = ARENA_Y});
        a->weapon = 30; /* every hit does damage, whatever the bonus takes off */
        d->dir = DX_LEFT;
        a->dir = DX_RIGHT;
        d->attack_cn = a.nr();
        refill();
    }
    void refill()
    {
        d->a_hp = HUGE_HP;
    }
};

/* one blow of a at d, who has all his hit points again, with this roll of the die (0..19): the damage before it is
   quartered, 0 for a miss */
int blow(Character a, Character d, int roll)
{
    const int fought = d->attack_cn;

    d->a_hp = HUGE_HP;
    a->attack_cn = (unsigned short)d.nr();
    next_roll(roll);
    a.attack(d, 0);
    d->attack_cn = (unsigned short)fought; /* (a blow makes him fight back) */
    return (HUGE_HP - d->a_hp) / 250;
}

/* the chance of a to hit d, in twentieths: every roll below it hits, none from it on */
int chance_to_hit(Character a, Character d)
{
    int hits = 0;

    while (hits < 20 && blow(a, d, hits)) {
        hits++;
    }
    for (int roll = hits; roll < 20; roll++) {
        CHECK(blow(a, d, roll) == 0);
    }
    return hits;
}

} // namespace

TEST_CASE("attacking: the chance to hit and the damage bonus follow the difference of the skills, band by band")
{
    struct Band {
        int from, chance, bonus;
    };
    /* the lowest difference of each band */
    const Band bands[] = {{-1000, 1, -16}, {-40, 2, -8}, {-36, 3, -4}, {-32, 4, -2}, {-28, 5, -1}, {-24, 6, 0},
                          {-20, 7, 0},     {-16, 8, 0},  {-12, 9, 0},  {-8, 10, 0},  {-4, 11, 0},  {0, 12, 0},
                          {1, 13, 0},      {4, 14, 0},   {8, 15, 0},   {12, 16, 1},  {16, 17, 2},  {20, 18, 3},
                          {24, 19, 4},     {28, 19, 5},  {32, 19, 10}, {36, 19, 15}, {40, 19, 20}};
    BlankWorld w;
    Duel duel(0, 0);

    duel.a->skill[SK_KARATE][ST_TOTAL] = duel.d->skill[SK_KARATE][ST_TOTAL] = 0;
    duel.a->skill[SK_HAND][ST_TOTAL] = duel.d->skill[SK_HAND][ST_TOTAL] = 100;
    const int even = blow(duel.a, duel.d, 0); /* the same dice every time: only the bonus differs */

    for (int diff = -60; diff <= 60; diff++) {
        Band want = bands[0];

        for (const Band &b : bands) {
            if (diff >= b.from) {
                want = b;
            }
        }
        INFO("difference ", diff);
        duel.a->skill[SK_HAND][ST_TOTAL] = (unsigned char)(100 + diff);
        CHECK(chance_to_hit(duel.a, duel.d) == want.chance);
        CHECK(blow(duel.a, duel.d, 0) - even == want.bonus);
    }
}

TEST_CASE("attacking: the damage is the weapon's and a die, up to half the strength more, and one or two dice more for "
          "the two best rolls")
{
    BlankWorld w;
    Duel duel(60, 60);
    struct Row {
        int strength, roll, least, most;
    };
    /* a weapon of 30; a strength of 3 or less adds nothing */
    const Row rows[] = {{3, 0, 33, 48},  {3, 1, 32, 42},   {3, 2, 31, 36},
                        {3, 11, 31, 36}, {20, 11, 31, 45}, {4, 11, 31, 37}};

    for (const Row &r : rows) {
        int least = 1 << 30, most = 0;

        INFO("strength ", r.strength, " roll ", r.roll);
        duel.a->attrib[AT_STREN][ST_TOTAL] = (unsigned char)r.strength;
        for (unsigned seed = 1; seed < 30000; seed++) {
            srandom(seed);
            if (RANDOM(20) != r.roll) {
                continue;
            }
            srandom(seed);
            duel.refill();
            duel.a->attack_cn = (unsigned short)duel.d.nr();
            duel.a.attack(duel.d, 0);
            const int dam = (HUGE_HP - duel.d->a_hp) / 250;

            least = std::min(least, dam);
            most = std::max(most, dam);
        }
        CHECK(least == r.least);
        CHECK(most == r.most);
    }
}

namespace {

/* a sword, an axe ... worn in the right hand */
Item wield(Character c, unsigned long long flags, int max_damage = 0)
{
    Item it = make_item({.name = "weapon", .flags = flags | IF_TAKE});

    world.map[it->x + it->y * MAPX].it = 0;
    it->x = it->y = 0;
    it->max_damage = max_damage;
    it->carried = (unsigned)c.nr();
    c->worn[WN_RHAND] = (unsigned)it.nr();
    return it;
}

} // namespace

TEST_CASE(
        "attacking: a defender who does not face the attacker, is struck from behind, is stunned or not fighting back "
        "loses ten points of skill for each")
{
    struct Case {
        const char *what;
        int dir;
        bool fights_back;
        int stunned;
        int chance;
    };
    /* equal skills: 12 of 20 to hit; each ten points of skill the defender loses move it up (15, 18; 19 at the top) */
    const Case cases[] = {{"facing and fighting", DX_LEFT, true, 0, 12},
                          {"not fighting back", DX_LEFT, false, 0, 15},
                          {"stunned", DX_LEFT, true, 1, 15},
                          {"stunned and not fighting back", DX_LEFT, false, 1, 15},
                          {"looking another way", DX_UP, true, 0, 15},
                          {"back turned", DX_RIGHT, true, 0, 18},
                          {"back turned and stunned", DX_RIGHT, true, 1, 19}};
    BlankWorld w;
    Duel duel(60, 60);

    for (const Case &c : cases) {
        INFO("row: ", c.what);
        duel.d->dir = (unsigned char)c.dir;
        duel.d->stunned = (decltype(duel.d->stunned))c.stunned;
        duel.d->attack_cn = c.fights_back ? (unsigned short)duel.a.nr() : 0;
        CHECK(chance_to_hit(duel.a, duel.d) == c.chance);
    }
}

TEST_CASE(
        "attacking: the war-time bonus is ten for an NPC and nothing for a player, bad luck costs a player a point of "
        "skill and another for each 250")
{
    BlankWorld w;
    Character pl = make_player({.name = "P", .skill = 60, .x = ARENA_X, .y = ARENA_Y});
    Character npc = make_npc({.name = "N", .skill = 60, .x = ARENA_X + 1, .y = ARENA_Y});

    pl->weapon = npc->weapon = 30;
    pl->dir = DX_RIGHT;
    npc->dir = DX_LEFT;
    pl->attack_cn = (unsigned short)npc.nr();
    npc->attack_cn = (unsigned short)pl.nr();
    CHECK(chance_to_hit(pl, npc) == 12);
    CHECK(chance_to_hit(npc, pl) == 12);
    globals()->flags |= GF_MAYHEM;
    CHECK(chance_to_hit(pl, npc) == 9);  /* the player is 10 behind */
    CHECK(chance_to_hit(npc, pl) == 15); /* the NPC is 10 ahead */
    globals()->flags &= ~GF_MAYHEM;

    struct Row {
        int luck, hitting, hit; /* the player's chance, and the NPC's to hit him */
    };
    /* off his skill: 5000 none, -1 and -249 one, -250 two, -749 three, -750 four, -1000 five */
    for (const Row &r :
         {Row{5000, 12, 12}, Row{-1, 11, 13}, Row{-749, 11, 13}, Row{-750, 11, 14}, Row{-1000, 10, 14}}) {
        INFO("luck ", r.luck);
        pl->luck = npc->luck = r.luck; /* an NPC's counts for nothing */
        CHECK(chance_to_hit(pl, npc) == r.hitting);
        CHECK(chance_to_hit(npc, pl) == r.hit);
    }
}

TEST_CASE("fighting skill: the skill of the weapon in the right hand, else the better of karate and hand to hand")
{
    BlankWorld w;
    Character c = make_npc({.name = "Fighter", .x = ARENA_X, .y = ARENA_Y});
    struct WeaponKind {
        unsigned long long flag;
        int skill;
    };
    const WeaponKind kinds[] = {{IF_WP_SWORD, SK_SWORD}, {IF_WP_DAGGER, SK_DAGGER},   {IF_WP_AXE, SK_AXE},
                                {IF_WP_STAFF, SK_STAFF}, {IF_WP_TWOHAND, SK_TWOHAND}, {0, -1}};

    for (int s = 0; s < MAXSKILL; s++) {
        c->skill[s][ST_TOTAL] = 10 + s % 7;
    }
    c->skill[SK_KARATE][ST_TOTAL] = 22;
    c->skill[SK_HAND][ST_TOTAL] = 25;
    CHECK(c.fight_skill() == 25); /* the better of the two bare-handed skills */
    c->skill[SK_HAND][ST_TOTAL] = 21;
    CHECK(c.fight_skill() == 22);
    for (const WeaponKind &k : kinds) {
        const int sk = k.skill < 0 ? SK_KARATE : k.skill;

        c->skill[sk][ST_TOTAL] = 77;
        wield(c, k.flag);
        INFO("weapon flag ", k.flag);
        CHECK(c.fight_skill() == 77);
        c->skill[sk][ST_TOTAL] = sk == SK_KARATE ? 22 : 10 + sk % 7;
        Item(c->worn[WN_RHAND])->used = USE_EMPTY;
        c->worn[WN_RHAND] = 0;
    }
}

TEST_CASE("attacking: a stoned victim, or one the attacker may not hit, is not attacked at all")
{
    BlankWorld w;
    Character a = make_npc({.name = "A", .skill = 60, .x = ARENA_X, .y = ARENA_Y});
    Character d = make_npc({.name = "D", .skill = 60, .x = ARENA_X + 1, .y = ARENA_Y});

    a->attack_cn = d.nr();
    d->flags |= CF_STONED;
    d->a_hp = HUGE_HP;
    a.attack(d, 0);
    CHECK(a->attack_cn == 0);
    CHECK(a->cerrno == ERR_FAILED);
    CHECK(d->a_hp == HUGE_HP);
    CHECK(d->enemy[0] == 0);

    /* two players who are not in the Purple One's service */
    Character p1 = make_player({.name = "P1", .x = ARENA_X, .y = ARENA_Y + 4});
    Character p2 = make_player({.name = "P2", .x = ARENA_X + 1, .y = ARENA_Y + 4});
    Listener ear(MAXPLAYER - 1);

    ear.attach(p1.nr());
    p1->attack_cn = p2.nr();
    p2->a_hp = HUGE_HP;
    p1.attack(p2, 0);
    CHECK(p1->attack_cn == 0);
    CHECK(p1->cerrno == ERR_FAILED);
    CHECK(p2->a_hp == HUGE_HP);
    CHECK(told(ear).size() == 1);
}

TEST_CASE("attacking: the victim learns of up to four enemies, each once, and the attacker's target is remembered")
{
    BlankWorld w;
    Character d = make_npc({.name = "D", .skill = 60, .x = ARENA_X, .y = ARENA_Y});
    Character a[6];

    for (int n = 0; n < 6; n++) {
        a[n] = make_npc({.name = "A", .skill = 60, .x = ARENA_X + 1 + n % 2, .y = ARENA_Y - 2 + (n / 2) * 2});
    }
    d->a_hp = HUGE_HP;
    CHECK(a[0]->current_enemy == 0);
    a[0].attack(d, 0);
    CHECK(a[0]->current_enemy == d.nr());
    CHECK(d->enemy[0] == a[0].nr());
    a[0].attack(d, 0); /* again: not listed twice */
    CHECK(d->enemy[1] == 0);
    for (int n = 1; n < 6; n++) {
        d->a_hp = HUGE_HP;
        a[n].attack(d, 0);
    }
    for (int n = 0; n < 4; n++) {
        CHECK(d->enemy[n] == a[n].nr()); /* in the order they came */
    }
    CHECK(a[5]->current_enemy == d.nr()); /* the fifth and sixth were not listed, but still fought */
}

namespace {

struct Pair {
    Character cn, co;

    Pair(bool victim_player = false, bool attacker_player = false, int row = 0)
    {
        const int y = ARENA_Y + row * 3;

        cn = attacker_player ? make_player({.name = "Hitter", .skill = 50, .x = ARENA_X, .y = y})
                             : make_npc({.name = "Hitter", .skill = 50, .x = ARENA_X, .y = y});
        co = victim_player ? make_player({.name = "Victim", .skill = 50, .x = ARENA_X + 1, .y = y})
                           : make_npc({.name = "Victim", .skill = 50, .x = ARENA_X + 1, .y = y});
        co->a_hp = HUGE_HP;
        co->armor = 0;
    }
};

/* a spell on a character, in its first free spell slot */
Item give_spell(Character c, int skill, unsigned active)
{
    Item it = make_item({.name = "spell"});

    world.map[it->x + it->y * MAPX].it = 0;
    it->x = it->y = 0;
    it->temp = (decltype(it->temp))skill;
    it->active = active;
    it->carried = (unsigned)c.nr();
    for (int n = 0; n < MAXSPELL; n++) {
        if (!c->spell[n]) {
            c->spell[n] = (unsigned)it.nr();
            break;
        }
    }
    return it;
}

} // namespace

TEST_CASE("hurting: a blow is a quarter of its damage less the armor, a blast or holy water three quarters, a "
          "retaliation "
          "all of it")
{
    BlankWorld w;
    Pair p;
    struct Row {
        Blow blow;
        int armor, dam, loss, returned;
    };
    /* loss in thousandths of a hit point; the call returns whole points */
    const Row rows[] = {
            {Blow::plain, 0, 40, 10000, 10},   {Blow::plain, 10, 40, 7500, 7},     {Blow::plain, 40, 40, 0, 0},
            {Blow::plain, 50, 40, 0, 0},       {Blow::blast, 0, 40, 30000, 30},    {Blow::blast, 10, 40, 22500, 22},
            {Blow::blast, 50, 40, 0, 0},       {Blow::holy, 4, 40, 27000, 27},     {Blow::thorns, 0, 40, 40000, 40},
            {Blow::thorns, 30, 40, 40000, 40}, {Blow::thorns, 999, 40, 40000, 40},
    };

    for (const Row &r : rows) {
        INFO("blow ", (int)r.blow, " armor ", r.armor, " damage ", r.dam);
        p.co->a_hp = HUGE_HP;
        p.co->armor = (decltype(p.co->armor))r.armor;
        const int ret = p.co.hurt(p.cn, r.dam, r.blow);

        CHECK(HUGE_HP - p.co->a_hp == r.loss);
        CHECK(ret == r.returned);
    }
}

TEST_CASE("hurting: an immortal or a body takes nothing; a blow leaves its mark on the tile by how hard it was")
{
    BlankWorld w;
    Pair p;
    const int m = XY2M(p.co->x, p.co->y);

    p.co->flags |= CF_IMMORTAL;
    CHECK(p.co.hurt(p.cn, 100, Blow::plain) == 0);
    CHECK(p.co->a_hp == HUGE_HP);
    p.co->flags &= ~CF_IMMORTAL;

    p.co->flags |= CF_BODY;
    CHECK(p.co.hurt(p.cn, 100, Blow::plain) == 0);
    CHECK(p.co->a_hp == HUGE_HP);
    p.co->flags &= ~CF_BODY;

    struct Mark {
        Blow blow;
        int dam;
        unsigned long long want; /* what the tile is marked with, in addition to nothing before */
    };
    const unsigned long long hurt1 = MF_GFX_INJURED1, hurt2 = MF_GFX_INJURED2;
    const Mark marks[] = {{Blow::plain, 20, MF_GFX_INJURED},                  /* 5000 thousandths */
                          {Blow::plain, 60, MF_GFX_INJURED | hurt1},          /* 15000 */
                          {Blow::plain, 140, MF_GFX_INJURED | hurt2},         /* 35000 */
                          {Blow::plain, 300, MF_GFX_INJURED | hurt1 | hurt2}, /* 75000 */
                          {Blow::thorns, 5, MF_GFX_INJURED},                  /* retaliation: 5000 */
                          {Blow::blast, 100, 0}};                             /* a blast shows nothing */
    for (const Mark &k : marks) {
        const unsigned long long all = MF_GFX_INJURED | hurt1 | hurt2;

        INFO("blow ", (int)k.blow, " damage ", k.dam);
        Tile(m)->flags &= ~all;
        p.co.hurt(p.cn, k.dam, k.blow);
        CHECK((Tile(m)->flags & all) == k.want);
        CHECK(effects_of(FX_INJURED) == (k.want != 0)); /* what takes the mark off again */
        for (Effect fx : Effect::all()) {
            fx->used = USE_EMPTY;
        }
    }
}

TEST_CASE("hurting: the attacker earns experience for the blows it lands, but not on players, masters, blasts or "
          "retaliations")
{
    BlankWorld w;
    Pair p;
    const int blow = 400; /* 100 points of damage: 25000 thousandths, 6 experience before scaling */

    p.cn->points_tot = p.cn->points = 1000;
    const int earned = p.cn.scale_exp(p.co, 25000 / 4000);

    REQUIRE(earned > 0);
    p.co.hurt(p.cn, blow / 4, Blow::plain);
    const int after_blow = p.cn->points_tot;

    CHECK(after_blow == 1000 + earned);
    CHECK(p.cn->points == after_blow);
    p.co.hurt(p.cn, 100, Blow::holy); /* holy water: no experience */
    CHECK(p.cn->points_tot == after_blow);
    p.co.hurt(p.cn, 100, Blow::thorns);
    CHECK(p.cn->points_tot == after_blow);
    p.cn->npc_state.master = p.co.nr(); /* hurting one's master earns nothing */
    p.co.hurt(p.cn, 100, Blow::plain);
    CHECK(p.cn->points_tot == after_blow);
    p.cn->npc_state.master = 0;

    Pair q(true, false, 1); /* a player victim gives no experience for being hit */
    q.cn->points_tot = q.cn->points = 1000;
    q.co.hurt(q.cn, 100, Blow::plain);
    CHECK(q.cn->points_tot == 1000);

    Pair r(false, false, 2); /* a ghost companion neither, unless it is a thrall */
    r.cn->points_tot = r.cn->points = 1000;
    r.co->temp = CT_COMPANION;
    r.co.hurt(r.cn, 100, Blow::plain);
    CHECK(r.cn->points_tot == 1000);
    r.co->flags |= CF_THRALL;
    r.co.hurt(r.cn, 100, Blow::plain);
    CHECK(r.cn->points_tot > 1000);
}

TEST_CASE("hurting: a magic shield takes the blow first, and goes when it is spent")
{
    BlankWorld w;
    Pair p;
    Item shield = give_spell(p.co, SK_MSHIELD, 100 * 1024); /* a high shield: active / 1024 + 1 = 101 */

    p.co->armor = 5;
    p.co.hurt(p.cn, 100, Blow::plain);
    /* the shield pays (damage + its own 101 - armor) * 5 from what it has left */
    CHECK(shield->active == 100 * 1024 - (100 + 101 - 5) * 5);
    CHECK(shield->armor[1] == (int)shield->active / 1024 + 1);
    CHECK(shield->power == (int)shield->active / 256);
    CHECK(p.co->spell[0] == (unsigned)shield.nr());
    CHECK(p.co.has(CF_UPDATE)); /* his armor is worked out with what is left of it */

    shield->active = 300; /* nearly spent: the blow takes it away */
    p.co->flags &= ~CF_UPDATE;
    p.co.hurt(p.cn, 100, Blow::plain);
    CHECK(p.co.has(CF_UPDATE));
    CHECK(p.co->spell[0] == 0);
    CHECK(shield->used == USE_EMPTY);
}

TEST_CASE("hurting: a player is warned when nearly dead, and the blow that kills is told to both")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.co.nr());
    p.co->luck = 0;
    p.co->a_hp = 20000;
    p.co.hurt(p.cn, 4, Blow::plain); /* 1000 off: plenty left */
    CHECK(told(ear).empty());
    p.co.hurt(p.cn, 40, Blow::plain); /* 10000 off: 9000 left: still not */
    CHECK(told(ear).empty());
    p.co.hurt(p.cn, 4, Blow::plain); /* 8000 left: just under the limit */
    p.co->a_hp = 8500;
    p.co.hurt(p.cn, 4, Blow::plain); /* 7500 left */
    std::vector<std::string> lines = told(ear);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].find("almost dead") != std::string::npos);

    p.co->a_hp = 600;
    p.co.hurt(p.cn, 4, Blow::plain); /* 1000 off: dead */
    lines = told(ear);
    REQUIRE(!lines.empty());
    bool fatal = false, named = false;
    for (const std::string &l : lines) {
        fatal = fatal || l.find("that blow was fatal") != std::string::npos;
        named = named || l.find("Hitter killed you") != std::string::npos;
    }
    CHECK(fatal);
    CHECK(named);
}

TEST_CASE("hurting: a killer nobody can see is somebody to the victim")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.co.nr());
    p.cn->flags |= CF_INVISIBLE;
    p.co->luck = 0;
    p.co->a_hp = 600;
    p.co.hurt(p.cn, 4, Blow::plain);
    bool somebody = false;
    for (const std::string &l : told(ear)) {
        somebody = somebody || l.find("Somebody killed you") != std::string::npos;
    }
    CHECK(somebody);
}

TEST_CASE("hurting: the thing hit with a gethit value hits back with a retaliation of up to that many points")
{
    BlankWorld w;
    Pair p;
    int least = 1 << 30, most = 0;

    p.co->gethit_dam = 6;
    srandom(3);
    for (int n = 0; n < 400; n++) {
        p.cn->a_hp = HUGE_HP;
        p.co->a_hp = HUGE_HP;
        p.co.hurt(p.cn, 40, Blow::plain);
        const int back = (HUGE_HP - p.cn->a_hp) / 1000;

        least = std::min(least, back);
        most = std::max(most, back);
    }
    CHECK(least == 1);
    CHECK(most == 6);
    p.cn->a_hp = HUGE_HP;
    p.co.hurt(p.cn, 40, Blow::holy); /* only a plain blow is answered */
    CHECK(p.cn->a_hp == HUGE_HP);
    p.co.hurt(p.cn, 40, Blow::thorns);
    CHECK(p.cn->a_hp == HUGE_HP);
}

TEST_CASE("hurting: thorns have nobody to hit back at when nobody dealt the blow, as with a trap")
{
    BlankWorld w;
    Pair p(false, true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.co.nr());
    p.co->gethit_dam = 6;
    p.co->a_hp = HUGE_HP;
    p.co.hurt(Character(), 250, Blow::plain);
    CHECK(p.co->a_hp < HUGE_HP);
    CHECK(all_told(ear) == ""); /* he killed nobody */
    CHECK(p.co->player.kills_at + p.co->player.kills_above + p.co->player.kills_below == 0);
    CHECK(Character(0)->cerrno == 0);
    CHECK(!Tile::at(0, 0).has(MF_GFX_INJURED));
}

TEST_CASE("hurting: a deadly blow by nobody, as with a trap, names no killer and leaves no mark on the empty record")
{
    BlankWorld w;
    Pair p(false, true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.co.nr());
    p.co->luck = 0;
    p.co->a_hp = 600;
    p.co.hurt(Character(), 250, Blow::plain);
    const std::string said = all_told(ear);
    CHECK(has(said, "Oh dear, that blow was fatal.\n"));
    CHECK_FALSE(has(said, "killed you"));
    CHECK(Character(0)->cerrno == 0);
}

TEST_CASE("a kill by a player: alignment moves by a fiftieth of the victim's, kept between -7500 and 7500")
{
    BlankWorld w;
    Pair p(false, true);

    p.co->alignment = -10000;
    p.cn->alignment = 0;
    p.co.die(p.cn);
    CHECK(p.cn->alignment == 200);

    Pair q(false, true, 1);
    q.co->alignment = -10000;
    q.cn->alignment = 7400;
    q.co.die(q.cn);
    CHECK(q.cn->alignment == 7500);

    Pair r(false, true, 2);
    r.co->alignment = 10000;
    r.cn->alignment = -7400;
    r.co.die(r.cn);
    CHECK(r.cn->alignment == -7500);
}

TEST_CASE("a kill by a player: the Purple One's priest offers the way to the purple, or is thanked")
{
    BlankWorld w;
    Pair p(false, true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.cn.nr());
    p.co->temp = CT_PRIEST;
    globals()->ticker = 4321;
    p.co.die(p.cn);
    std::string said = all_told(ear);
    CHECK(has(said, "So, you want to be a player killer"));
    CHECK(has(said, "type #purple now"));
    CHECK(p.cn->player.purple_asked == 4321);

    Pair q(false, true, 1);
    Listener ear2(MAXPLAYER - 2);

    ear2.attach(q.cn.nr());
    q.cn->kindred |= KIN_PURPLE;
    q.co->temp = CT_PRIEST;
    q.co.die(q.cn);
    said = all_told(ear2);
    CHECK(has(said, "that felt good"));
    CHECK_FALSE(has(said, "player killer"));
    CHECK(q.cn->player.purple_asked == 0);
}

TEST_CASE("a kill by a player: killing a shopkeeper angers the gods more each time, to five thousand")
{
    BlankWorld w;
    Pair p(false, true);
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.cn.nr());
    p.cn->luck = 0;
    p.co->flags |= CF_INNOCENT;
    p.co.die(p.cn);
    CHECK(has(all_told(ear), "a god look into your soul"));
    CHECK(p.cn->player.shop_kills == 1);
    CHECK(p.cn->luck == -100);

    p.cn->player.shop_kills = 48;
    p.cn->luck = 0;
    Pair q(false, false, 1);
    q.co->flags |= CF_INNOCENT;
    q.co.die(p.cn);
    CHECK(p.cn->player.shop_kills == 49);
    CHECK(p.cn->luck == -4900);
    Pair r(false, false, 2);
    r.co->flags |= CF_INNOCENT;
    r.co.die(p.cn);
    CHECK(p.cn->player.shop_kills == 50);
    CHECK(p.cn->luck == -4900 - 5000);
}

TEST_CASE("a kill by a player: counted as at, above or below the player's rank, and in the black stronghold")
{
    BlankWorld w;
    struct Row {
        int rank_gap; /* the victim's rank minus the killer's */
        int group;
    };
    const Row rows[] = {{0, 0}, {2, 0}, {-2, 0}, {3, 0}, {-3, 0}, {0, 27}, {5, 27}, {-5, 27}};
    int at = 0, above = 0, below = 0, bs_at = 0, bs_above = 0, bs_below = 0, n = 0;
    Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});

    killer->points_tot = Ranks::start[10];
    for (const Row &r : rows) {
        Character victim = make_npc({.name = "Victim", .x = ARENA_X + 2 + n++, .y = ARENA_Y});
        const int victim_rank = killer.rank() + r.rank_gap;

        victim->points_tot = Ranks::start[victim_rank - 1];
        victim->any.group = (decltype(victim->any.group))r.group;
        victim.die(killer);
        if (std::abs(r.rank_gap) < 3) {
            at++;
            bs_at += r.group == 27;
        } else if (r.rank_gap > 0) {
            above++;
            bs_above += r.group == 27;
        } else {
            below++;
            bs_below += r.group == 27;
        }
    }
    CHECK(killer->player.kills_at == at);
    CHECK(killer->player.kills_above == above);
    CHECK(killer->player.kills_below == below);
    CHECK(killer->player.bskills_at == bs_at);
    CHECK(killer->player.bskills_above == bs_above);
    CHECK(killer->player.bskills_below == bs_below);
    CHECK(killer->player.player_kills == 0); /* none of them were players */
}

TEST_CASE("a death: a player's luck recovers a little, deaths and the killer are written down")
{
    BlankWorld w;
    Pair p(true, true);

    p.co->luck = -5;
    p.co->player.deaths = 2;
    globals()->mdday = 7;
    globals()->mdyear = 3;
    p.co.die(p.cn);
    CHECK(p.co->luck == 0); /* ten better, never above nothing */
    CHECK(p.co->player.deaths == 3);
    CHECK(p.co->player.killed_by_character == p.cn.nr());
    CHECK(p.co->player.killed_by_template == 0);
    CHECK(p.co->player.death_date == 7 + 3 * 300);
    CHECK(p.cn->player.player_kills == 1); /* the killer killed a player */
    p.co->luck = -50;
    p.co.die(p.cn);
    CHECK(p.co->luck == -40);

    Pair q(true, false, 1);
    q.cn->temp = 777;
    q.co.die(q.cn);
    CHECK(q.co->player.killed_by_character == 0);
    CHECK(q.co->player.killed_by_template == 777);
    q.co.die(Character()); /* of nothing in particular */
    CHECK(q.co->player.killed_by_character == 0);
    CHECK(q.co->player.killed_by_template == 0);
}

namespace {

/* an item the character carries (in its backpack, or worn or in its hand) */
Item carry(Character c, int where, int slot, int temp = 0)
{
    Item it = make_item({.name = "thing"});

    world.map[it->x + it->y * MAPX].it = 0;
    it->x = it->y = 0;
    if (temp) {
        it->temp = (decltype(it->temp))temp;
    }
    it->carried = (unsigned)c.nr();
    if (where == 0) {
        c->item[slot] = (unsigned)it.nr();
    } else if (where == 1) {
        c->worn[slot] = (unsigned)it.nr();
    } else {
        c.hand().hold(it);
    }
    return it;
}

/* the body a player left: the used character marked CF_BODY whose corpse owner is the player */
Character body_of(Character player)
{
    for (Character c : Character::all()) {
        if (c.has(CF_BODY) && (int)c->corpse.owner == player.nr()) {
            return c;
        }
    }
    return Character();
}

} // namespace

TEST_CASE("a player's death: what he carried goes into a body, the player is back at the temple with ten hit points")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);
    Character pl = p.co;

    ear.attach(pl.nr());
    pl->temple_x = ARENA_X - 20;
    pl->temple_y = ARENA_Y;
    pl->gold = 500;
    Item a = carry(pl, 0, 0), b = carry(pl, 0, MAXINV - 1), c = carry(pl, 1, 0), d = carry(pl, 1, MAXWORN - 1),
         held = carry(pl, 2, 0);
    Item spell = give_spell(pl, SK_BLESS, 1000);
    Item lag = carry(pl, 0, 5, IT_LAGSCROLL); /* a lag scroll cannot be given: it is lost with the player */

    pl->attack_cn = p.cn.nr();
    pl->enemy[2] = p.cn.nr();
    pl->stunned = 4;
    pl->goto_x = 7;
    pl->status = 160; /* in the middle of a blow */
    pl->hp[ST_BARE] = 200;
    pl->mana[ST_BARE] = 100;
    pl.update();
    pl.die(p.cn);

    Character body = body_of(pl);
    REQUIRE(body);
    for (Item it : {a, b, c, d, held}) {
        CHECK(it->carried == (unsigned)body.nr());
    }
    CHECK(body->item[0] == (unsigned)a.nr()); /* the body is a copy of the player, and keeps what was dropped */
    CHECK(body->item[MAXINV - 1] == (unsigned)b.nr());
    CHECK(body->worn[0] == (unsigned)c.nr());
    CHECK(body->worn[MAXWORN - 1] == (unsigned)d.nr());
    CHECK(body->item[5] == 0);
    CHECK(body->gold == 500);
    CHECK(body->a_hp == 0);
    CHECK(body.has(CF_BODY));
    CHECK(body->corpse.was_player == 1);
    CHECK(body->corpse.owner == pl.nr());
    CHECK(body->corpse.age == 0);
    CHECK(body->connection == 0); /* he plays on, the body does not */
    CHECK(pl->connection == ear.nr);
    CHECK(body->attack_cn == 0);
    CHECK(body->enemy[2] == 0);
    CHECK(body->status < 8); /* standing, not in the middle of the blow */
    CHECK(body->stunned == 0);
    CHECK(body->goto_x == 0);
    CHECK(body.has(CF_UPDATE));
    CHECK(Tile::at(body->x, body->y)->ch == (unsigned)body.nr()); /* it lies where he stood */
    CHECK(holds_well(body));
    CHECK(pl->status < 8);
    CHECK(Tile::at(pl->x, pl->y)->ch == (unsigned)pl.nr());
    CHECK(pl->item[0] == 0);
    CHECK(pl->item[MAXINV - 1] == 0);
    CHECK(pl->worn[0] == 0);
    CHECK(pl->worn[MAXWORN - 1] == 0);
    CHECK(pl.hand().empty());
    CHECK(pl->gold == 0);
    CHECK(spell->used == USE_EMPTY);
    CHECK(pl->spell[0] == 0);
    CHECK(lag->used == USE_EMPTY);
    CHECK(pl->item[5] == 0);
    CHECK(pl->a_hp == 10000);
    CHECK(pl->x == ARENA_X - 20);
    CHECK(pl->y == ARENA_Y);
    CHECK(pl->attack_cn == 0);
    CHECK(pl->enemy[2] == 0);
    CHECK(pl->stunned == 0);
    CHECK(pl->goto_x == 0);
    /* a tenth of the bare hit points and mana is lost for good (but never below 50) */
    CHECK(pl->hp[ST_BARE] == 180);
    CHECK(pl->mana[ST_BARE] == 90);
    const std::string said = all_told(ear);
    CHECK(has(said, "You lost 20 hitpoints permanently"));
    CHECK(has(said, "You lost 10 mana permanently"));
}

TEST_CASE("a player's death: the minimum of hit points and mana is kept, and a player at his temple is moved aside")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);
    Character pl = p.co;

    ear.attach(pl.nr());
    pl->temple_x = pl->x;
    pl->temple_y = pl->y;
    pl->hp[ST_BARE] = 50;
    pl->mana[ST_BARE] = 50;
    const int x = pl->x, y = pl->y;

    pl.die(p.cn);
    const std::string said = all_told(ear);

    CHECK(has(said, "already at the minimum"));
    CHECK(pl->hp[ST_BARE] == 50);
    CHECK(pl->mana[ST_BARE] == 50);
    CHECK(pl->x == x + 4); /* the body lies where he fell and he stands four tiles away */
    CHECK(pl->y == y + 4);
}

TEST_CASE("a player's death beside his temple: he comes back next to his body, not onto its tile")
{
    BlankWorld w;
    Pair p(true);
    Character pl = p.co;
    const int x = pl->x, y = pl->y;

    pl->temple_x = p.cn->x; /* somebody stands on it, and the tile tried next is where he dies */
    pl->temple_y = p.cn->y;
    REQUIRE(x == p.cn->x + 1);
    REQUIRE(y == p.cn->y);
    pl.die(p.cn);

    const Character body = body_of(pl);
    REQUIRE(body);
    CHECK(body->x == x);
    CHECK(body->y == y);
    CHECK(Tile::at(x, y)->ch == (unsigned)body.nr());
    CHECK(pl->x * MAPX + pl->y != x * MAPX + y);
    CHECK(abs(pl->x - p.cn->x) + abs(pl->y - p.cn->y) <= 4);
    CHECK(Tile::at(pl->x, pl->y)->ch == (unsigned)pl.nr());
    tick(30); /* the body is in its grave */
    CHECK(Tile::at(pl->x, pl->y)->ch == (unsigned)pl.nr());
}

TEST_CASE("a player's death with no room at any temple: he comes back beside his body")
{
    BlankWorld w;
    Pair p(true);
    const Character pl = p.co;
    const int x = pl->x, y = pl->y;

    pl->temple_x = ARENA_X - 40;
    pl->temple_y = ARENA_Y;
    for (const Place full : {Place{pl->temple_x, pl->temple_y}, TEMPLE_OF_SKUA}) {
        for (int tx = full.x - 8; tx <= full.x + 8; tx++) {
            for (int ty = full.y - 8; ty <= full.y + 8; ty++) {
                if (abs(tx - x) + abs(ty - y) > 2) { /* (the arena is not far) */
                    Tile::at(tx, ty)->flags |= MF_MOVEBLOCK;
                }
            }
        }
    }
    pl.die(p.cn);
    const Character body = body_of(pl);
    REQUIRE(body);
    CHECK(Tile::at(x, y)->ch == (unsigned)body.nr());
    CHECK(Tile::at(pl->x, pl->y)->ch == (unsigned)pl.nr());
    CHECK(abs(pl->x - x) + abs(pl->y - y) <= 2);
}

TEST_CASE("a player's death: the light of what he wore stays with his body, and goes with it into the grave")
{
    BlankWorld w;
    Pair p(true);
    Character pl = p.co;
    const Tile here = Tile::at(pl->x, pl->y);

    pl->temple_x = ARENA_X - 40;
    pl->temple_y = ARENA_Y;
    make_item({.name = "lamp", .x = pl->x, .y = pl->y + 2}); /* light that must stay */
    game().map.add_light(pl->x, pl->y + 2, 100);
    const int without = here->light;
    REQUIRE(without > 0);

    const Item cloak = carry(pl, 1, WN_CLOAK);
    cloak->light[0] = 40;
    pl.recompute();
    const int with = here->light, there = Tile::at(pl->temple_x, pl->temple_y)->light;
    REQUIRE(with > without);
    pl.die(p.cn);
    REQUIRE(cloak->carried == body_of(pl).nr());
    CHECK(here->light == with);
    tick();
    CHECK(here->light == with);
    CHECK(Tile(pl.pos())->light == there); /* he does not shine any more */
    tick(30);
    CHECK(here->light == without);
}

TEST_CASE("a player's death: what he has at the bank is not with his body")
{
    BlankWorld w;
    Pair p(true);
    Character pl = p.co;
    const Item stored = carry(pl, 0, 0);

    pl->item[0] = 0;
    pl->depot[3] = (unsigned)stored.nr();
    pl.die(p.cn);
    const Character body = body_of(pl);
    REQUIRE(body);
    CHECK(body->depot[3] == 0);
    CHECK(pl->depot[3] == (unsigned)stored.nr());
    CHECK(stored->carried == (unsigned)pl.nr());
}

TEST_CASE("a player's death: a guardian angel keeps what he has and the loss of points; gods lose no points")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);
    Character pl = p.co;

    ear.attach(pl.nr());
    pl->temple_x = ARENA_X - 20;
    pl->temple_y = ARENA_Y;
    pl->gold = 500;
    Item kept = carry(pl, 0, 0), worn = carry(pl, 1, WN_BODY), held = carry(pl, 2, 0);
    Item angel = give_spell(pl, SK_WIMPY, 0);

    angel->power = 400; /* wimp 200: higher than any roll */
    pl->hp[ST_BARE] = 200;
    pl.die(p.cn);
    Character body = body_of(pl);
    REQUIRE(body);
    for (Item it : {kept, worn, held}) {
        CHECK(it->carried == (unsigned)pl.nr());
    }
    CHECK(pl->item[0] == (unsigned)kept.nr());
    CHECK(pl->worn[WN_BODY] == (unsigned)worn.nr());
    CHECK(pl.hand().holds(held));
    CHECK(body->item[0] == 0u); /* and the body, a copy of him, does not have them too */
    CHECK(body->worn[WN_BODY] == 0u);
    CHECK(body.hand().empty());
    CHECK(pl->gold == 500);
    CHECK(pl->hp[ST_BARE] == 200);
    CHECK(has(all_told(ear), "Guardian Angel is really helpful"));

    Pair q(true, false, 1);
    Listener ear2(MAXPLAYER - 2);

    ear2.attach(q.co.nr());
    q.co->flags |= CF_GOD;
    q.co->hp[ST_BARE] = 200;
    q.co.die(q.cn);
    CHECK(q.co->hp[ST_BARE] == 200);
    CHECK_FALSE(has(all_told(ear2), "permanently"));
}

TEST_CASE("a player's death: money in his hand goes to his purse first, which he keeps or loses as a whole")
{
    for (bool angel : {false, true}) {
        INFO("with an angel: ", angel);
        BlankWorld w;
        Pair p(true);
        Character pl = p.co;

        pl->temple_x = ARENA_X - 20;
        pl->temple_y = ARENA_Y;
        pl->gold = 500;
        pl.hand().hold_money(1234);
        if (angel) {
            give_spell(pl, SK_WIMPY, 0)->power = 400; /* higher than any roll */
        }
        pl.die(p.cn);
        Character body = body_of(pl);
        REQUIRE(body);
        CHECK(pl.hand().empty());
        CHECK(body.hand().empty());
        CHECK(pl->gold == (angel ? 1734 : 0));
        CHECK(body->gold == (angel ? 0 : 1734));
    }
}

TEST_CASE("a player's death in the arena: nothing is lost and no angel is mentioned")
{
    BlankWorld w;
    Pair p(true, true);
    Listener ear(MAXPLAYER - 1);
    Character pl = p.co;

    ear.attach(pl.nr());
    Tile(XY2M(pl->x, pl->y))->flags |= MF_ARENA;
    Tile(XY2M(p.cn->x, p.cn->y))->flags |= MF_ARENA;
    pl->temple_x = ARENA_X - 20;
    pl->temple_y = ARENA_Y;
    pl->gold = 500;
    pl->hp[ST_BARE] = 200;
    Item kept = carry(pl, 0, 0);

    pl.die(p.cn);
    CHECK(kept->carried == (unsigned)pl.nr());
    CHECK(pl->gold == 500);
    CHECK(pl->hp[ST_BARE] == 200);
    CHECK_FALSE(has(all_told(ear), "Guardian Angel"));
    CHECK(p.cn->player.player_kills == 0); /* arena kills are not counted */
    CHECK(p.cn->alignment == 0);
}

TEST_CASE("a death in a crowded world: with no free character number the dying character stays as it is")
{
    BlankWorld w;
    Pair p(true);

    for (int n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_EMPTY) {
            Character(n)->used = USE_ACTIVE;
        }
    }
    p.co->gold = 77;
    p.co.die(p.cn);
    CHECK(p.co->gold == 77);
    CHECK(p.co->a_hp == HUGE_HP);
}

TEST_CASE("an NPC's death: it becomes its own body, forgets what it was doing and loses its spells")
{
    BlankWorld w;
    Pair p;
    Character npc = p.co;

    npc->flags |= CF_RESPAWN;
    npc->attack_cn = p.cn.nr();
    npc->goto_x = 9;
    npc->use_nr = 3;
    npc->stunned = 2;
    npc->current_enemy = p.cn.nr();
    npc->enemy[1] = p.cn.nr();
    Item spell = give_spell(npc, SK_BLESS, 5000);
    Item loot = carry(npc, 0, 2);

    p.cn->enemy[0] = npc.nr(); /* the killer's list forgets the dead */
    npc.die(p.cn);
    CHECK(npc.has(CF_BODY));
    CHECK(npc.has(CF_RESPAWN));
    CHECK(npc->a_hp == 0);
    CHECK(npc->corpse.was_player == 0);
    CHECK(npc->corpse.age == 0);
    CHECK(npc->attack_cn == 0);
    CHECK(npc->goto_x == 0);
    CHECK(npc->use_nr == 0);
    CHECK(npc->stunned == 0);
    CHECK(npc->current_enemy == 0);
    CHECK(npc->enemy[1] == 0);
    CHECK(npc->spell[0] == 0);
    CHECK(spell->used == USE_EMPTY);
    CHECK(npc->item[2] == (unsigned)loot.nr()); /* what it carried is still on the body */
    CHECK(p.cn->enemy[0] == 0);

    Pair q(false, false, 1);
    q.co.die(q.cn); /* without the respawn flag, the body has none either */
    CHECK(q.co.has(CF_BODY));
    CHECK_FALSE(q.co.has(CF_RESPAWN));
}

TEST_CASE("an NPC's death: an imp who played it is back in his own body")
{
    BlankWorld w;
    Pair p;
    const Character imp = make_player({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 20});
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.co.nr());
    p.co->flags |= CF_USURP;
    p.co->any.usurped_by = imp.nr();
    imp->flags |= CF_CCP;
    p.co.die(p.cn);
    CHECK(p.co.is_body());
    CHECK(imp->connection == ear.nr);
    CHECK(ear.c.usnr == imp.nr());
    CHECK_FALSE(imp.has(CF_CCP));
}

TEST_CASE("an NPC's death: a killer who senses magic is told of rare weapons, scrolls and potions in the grave")
{
    BlankWorld w;
    Pair p(false, true);
    Character npc = p.co;
    Listener ear(MAXPLAYER - 1);

    ear.attach(p.cn.nr());
    for (int temp : {280, 281}) {
        define_rare_weapon(temp);
    }
    define_item_template(700, {.name = "scroll", .flags = IF_SCROLL});
    define_item_template(101, {.name = "potion", .flags = IF_POTION});
    carry(npc, 1, WN_RHAND, 280); /* a unique weapon in the hand */
    Item rare = carry(npc, 0, 0, 281), scroll = carry(npc, 0, 1, 700), potion = carry(npc, 0, 2, 101),
         plain = carry(npc, 0, 3, 5), mundane_scroll = carry(npc, 0, 4, 700);
    for (Item it : {rare, scroll, potion}) {
        it->flags |= IF_MAGIC;
    }
    plain->flags |= IF_MAGIC;
    (void)mundane_scroll; /* not magic: not noticed */

    p.cn->skill[SK_SENSE][ST_TOTAL] = 0;
    npc.die(p.cn);
    CHECK_FALSE(has(all_told(ear), "tumble into the grave"));

    Pair q(false, true, 1);
    Listener ear2(MAXPLAYER - 2);

    ear2.attach(q.cn.nr());
    carry(q.co, 1, WN_RHAND, 280);
    Item rare2 = carry(q.co, 0, 0, 281), scroll2 = carry(q.co, 0, 1, 700), potion2 = carry(q.co, 0, 2, 101);
    for (Item it : {rare2, scroll2, potion2}) {
        it->flags |= IF_MAGIC;
    }
    Item plain2 = carry(q.co, 0, 3, 5), mundane2 = carry(q.co, 0, 4, 700);
    plain2->flags |= IF_MAGIC;
    (void)mundane2;
    q.cn->skill[SK_SENSE][ST_TOTAL] = 250; /* above any roll of 200 */
    Item belt = carry_item(q.co, Carried::pack, 5, {.name = "belt", .flags = IF_MAGIC, .placement = PL_BELT});
    (void)belt;
    q.co.die(q.cn);
    const std::string said = all_told(ear2);
    auto count = [&](const char *part) {
        int n = 0;

        for (size_t at = said.find(part); at != std::string::npos; at = said.find(part, at + 1)) {
            n++;
        }
        return n;
    };
    CHECK(count("a rare weapon") == 2); /* the sword in the hand, the unique in the pack */
    CHECK(count("a magical scroll") == 1);
    CHECK(count("a magical potion") == 1);
    CHECK(count("a magical belt") == 1);
    CHECK(count("tumble into the grave") == 5);
}

TEST_CASE("a kill by a player: the first of each monster class earns twenty-five times its score, once, in every word "
          "of the "
          "flags")
{
    BlankWorld w;
    Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(killer.nr());
    CHECK_FALSE(killer.killed_class(3)); /* the call also marks the class */
    CHECK(killer.killed_class(3));
    CHECK(killer->player.kill_flags[0] == 1u << 3);
    CHECK_FALSE(killer.killed_class(31));
    CHECK_FALSE(killer.killed_class(32));
    CHECK_FALSE(killer.killed_class(63));
    CHECK_FALSE(killer.killed_class(64));
    CHECK_FALSE(killer.killed_class(95));
    CHECK_FALSE(killer.killed_class(96));
    CHECK_FALSE(killer.killed_class(127));
    CHECK(killer->player.kill_flags[0] == ((1u << 3) | (1u << 31)));
    CHECK(killer->player.kill_flags[1] == (1u | (1u << 31)));
    CHECK(killer->player.kill_flags[2] == (1u | (1u << 31)));
    CHECK(killer->player.kill_flags[3] == (1u | (1u << 31)));
    CHECK(killer.killed_class(127));

    Character victim = make_npc({.name = "Victim", .x = ARENA_X + 2, .y = ARENA_Y});

    victim->monster_class = 33; /* Private Grolm */
    victim->points_tot = Ranks::start[8];
    killer->points_tot = killer->points = 0;
    victim.die(killer);
    const std::string said = all_told(ear);
    CHECK(has(said, "You just killed your first Private Grolm. Good job."));
    CHECK(killer->points_tot > 0);
    const int after_first = killer->points_tot;

    Character again = make_npc({.name = "Victim", .x = ARENA_X + 4, .y = ARENA_Y});
    again->monster_class = 33;
    again.die(killer);
    CHECK_FALSE(has(all_told(ear), "first"));
    CHECK(killer->points_tot >= after_first); /* the kill itself still counts, the bonus doesn't */
}

TEST_CASE("forgetting an enemy: everyone's list loses the one who is gone")
{
    BlankWorld w;
    Character a = make_npc({.name = "A", .x = ARENA_X, .y = ARENA_Y});
    Character b = make_npc({.name = "B", .x = ARENA_X + 2, .y = ARENA_Y});
    Character c = make_npc({.name = "C", .x = ARENA_X + 4, .y = ARENA_Y});

    a->enemy[0] = b.nr();
    a->enemy[3] = b.nr();
    a->enemy[1] = c.nr();
    c->enemy[2] = b.nr();
    b.forget_as_enemy();
    CHECK(a->enemy[0] == 0);
    CHECK(a->enemy[3] == 0);
    CHECK(a->enemy[1] == c.nr());
    CHECK(c->enemy[2] == 0);
}

TEST_CASE(
        "fleeing: no enemies is free, an enemy who hunts someone else drops off, the rest is a roll of stealth against "
        "perception")
{
    BlankWorld w;
    Character runner = make_player({.name = "Runner", .x = ARENA_X, .y = ARENA_Y});
    Character foe = make_npc({.name = "Foe", .x = ARENA_X + 2, .y = ARENA_Y});
    Character other = make_npc({.name = "Other", .x = ARENA_X + 4, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(runner.nr());
    CHECK(runner.can_flee()); /* nobody after him */

    runner->enemy[0] = foe.nr();
    foe->current_enemy = other.nr(); /* the foe has other business */
    foe->attack_cn = runner.nr();
    CHECK(runner.can_flee());
    CHECK(runner->enemy[0] == 0);

    runner->enemy[0] = foe.nr();
    foe->current_enemy = runner.nr();
    foe->attack_cn = 0; /* and one who is not attacking */
    CHECK(runner.can_flee());
    CHECK(runner->enemy[0] == 0);

    /* a real pursuer: the chance to get away is stealth * 15 / the pursuers' perception, at most 18 in 20 (a roll of 0
       to the chance gets through) */
    struct Row {
        int stealth, chance;
    };
    auto chased = [&] {
        runner->escape_timer = 0;
        runner->enemy[0] = foe.nr();
        foe->current_enemy = runner.nr();
        foe->attack_cn = runner.nr();
        foe->enemy[0] = runner.nr();
    };

    foe->skill[SK_PERCEPT][ST_TOTAL] = 100;
    for (const Row &r : {Row{0, 0}, Row{20, 3}, Row{40, 6}, Row{200, 18}}) {
        INFO("stealth ", r.stealth);
        runner->skill[SK_STEALTH][ST_TOTAL] = (decltype(runner->skill[0][0]))r.stealth;
        for (int roll = 0; roll < 20; roll++) {
            chased();
            next_roll(roll);
            CHECK((runner.can_flee() != 0) == (roll <= r.chance));
        }
    }

    /* escaping tells and ends the chase; failing tells, and no second try for a second */
    runner->skill[SK_STEALTH][ST_TOTAL] = 0;
    told(ear);
    chased();
    next_roll(0);
    CHECK(runner.can_flee());
    CHECK(has(all_told(ear), "You manage to escape!"));
    CHECK(runner->enemy[0] == 0);
    CHECK(foe->enemy[0] == 0);
    CHECK(runner->escape_timer == 0);

    chased();
    next_roll(1);
    CHECK_FALSE(runner.can_flee());
    CHECK(has(all_told(ear), "You cannot escape!"));
    CHECK(runner->escape_timer == TICKS);
    CHECK(runner->enemy[0] == foe.nr());
    next_roll(0);
    CHECK_FALSE(runner.can_flee()); /* held: no roll at all */
    CHECK(told(ear).empty());
}

TEST_CASE("experience: points are added and told, scaled by rank unless the rank is -1, and nothing for nothing")
{
    BlankWorld w;
    Character c = make_player({.name = "Learner", .x = ARENA_X, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(c.nr());
    c->points_tot = c->points = 1000;
    c.give_exp(-5, 0, -1); /* a negative amount is refused */
    CHECK(c->points_tot == 1000);
    c.give_exp(0, 0, -1);
    CHECK(c->points_tot == 1000);
    CHECK(told(ear).empty());

    c.give_exp(100, 0, -1);
    CHECK(c->points_tot == 1100);
    CHECK(c->points == 1100);
    std::string said = all_told(ear);
    CHECK(has(said, "You get 100 experience points."));
    CHECK(has(said, "Experience until next rank: 3800")); /* 4900 - 1100 */

    for (int rank : {0, 3, 10, 24}) {
        const int before = c->points_tot;
        const int want = c.scale_exp(rank, 1000);

        c.give_exp(1000, 0, rank);
        INFO("rank ", rank);
        CHECK(c->points_tot == before + want);
    }
    CHECK(c.scale_exp(24, 1000) != 1000); /* the scaling really is something */
    const int before = c->points_tot;

    c.give_exp(1000, 0, 25); /* a rank beyond 24 is not scaled */
    CHECK(c->points_tot == before + 1000);
}

TEST_CASE("experience: a follower of a stronger master earns by the master's rank")
{
    BlankWorld w;
    Character master = make_player({.name = "Master", .x = ARENA_X, .y = ARENA_Y});
    Character pet = make_npc({.name = "Pet", .x = ARENA_X + 2, .y = ARENA_Y});

    master->points_tot = Ranks::start[14];
    pet->points_tot = Ranks::start[2];
    pet->npc_state.master = master.nr();
    const int by_master = master.scale_exp(5, 4000), by_pet = pet.scale_exp(5, 4000);

    REQUIRE(by_master != by_pet);
    pet.give_exp(4000, 0, 5);
    CHECK(pet->points_tot == Ranks::start[2] + by_master);

    master->points_tot = 10; /* a weaker master changes nothing: the pet's own rank counts */
    const int before = pet->points_tot;

    pet.give_exp(4000, 0, 5);
    CHECK(pet->points_tot == before + by_pet);
}

TEST_CASE(
        "experience: a group shares what its leader gets, the members who see each other each a share, the leader the "
        "rest")
{
    BlankWorld w;
    Character lead = make_player({.name = "Lead", .x = ARENA_X, .y = ARENA_Y});
    Character b = make_player({.name = "B", .x = ARENA_X + 1, .y = ARENA_Y});
    Character c = make_player({.name = "C", .x = ARENA_X, .y = ARENA_Y + 1});
    Character far_away = make_player({.name = "Far", .x = ARENA_X + 200, .y = ARENA_Y + 200});
    Character left_group = make_player({.name = "Left", .x = ARENA_X + 1, .y = ARENA_Y + 1});

    lead->player.group_members[0] = b.nr();
    lead->player.group_members[1] = c.nr();
    lead->player.group_members[2] = far_away.nr();
    lead->player.group_members[3] = left_group.nr();
    for (Character m : {b, c, far_away}) {
        m->player.group_members[0] = lead.nr(); /* they have him in their group too */
    }
    for (Character m : {lead, b, c, far_away, left_group}) {
        m->points_tot = m->points = 0;
    }
    /* the leader, b and c: a third each (100 of 301: 100, 100 and 101); far away is not seen; left_group left */
    lead.give_exp(301, 1, -1);
    CHECK(b->points_tot == 100);
    CHECK(c->points_tot == 100);
    CHECK(lead->points_tot == 101);
    CHECK(far_away->points_tot == 0);
    CHECK(left_group->points_tot == 0);

    lead->points_tot = lead->points = 0;
    lead.give_exp(50, 1, -1);
    CHECK(b->points_tot == 116); /* 50 / 3 = 16 each, the leader keeps what is left */
    CHECK(c->points_tot == 116);
    CHECK(lead->points_tot == 18);
}

TEST_CASE("experience: a follower's group share is its master's to scale and keeps count; a loner earns none")
{
    BlankWorld w;
    Character master = make_player({.name = "Master", .x = ARENA_X, .y = ARENA_Y});
    Character pet = make_npc({.name = "Pet", .x = ARENA_X + 2, .y = ARENA_Y});
    Character loner = make_npc({.name = "Loner", .x = ARENA_X + 4, .y = ARENA_Y});

    master->points_tot = Ranks::start[12];
    pet->points_tot = Ranks::start[3];
    pet->npc_state.master = master.nr();
    pet.give_exp(1000, 1, 4);
    CHECK(pet->points_tot == Ranks::start[3] + master.scale_exp(4, 1000));
    CHECK(pet->npc_state.exp_earned == master.scale_exp(4, 1000));

    master->points_tot = 1; /* a weaker master: the pet's own rank */
    const int earned_before = pet->npc_state.exp_earned;

    pet.give_exp(1000, 1, 4);
    CHECK(pet->npc_state.exp_earned == earned_before + pet.scale_exp(4, 1000));

    loner->points_tot = 500;
    loner.give_exp(1000, 1, 4);
    CHECK(loner->points_tot == 500);
    CHECK(loner->npc_state.exp_earned == 0);
}

TEST_CASE("ranks: reaching a rank gives the class its points and the guards announce it, at most once a rank")
{
    BlankWorld w;
    struct Row {
        unsigned kindred;
        int hp, end, mana;
    };
    const Row rows[] = {{KIN_TEMPLAR, 15, 10, 5},   {KIN_ARCHTEMPLAR, 15, 10, 5}, {KIN_MERCENARY, 10, 10, 10},
                        {KIN_SORCERER, 10, 10, 10}, {KIN_WARRIOR, 10, 10, 10},    {KIN_SEYAN_DU, 10, 10, 10},
                        {KIN_HARAKIM, 5, 10, 15},   {KIN_ARCHHARAKIM, 5, 10, 15}};
    int n = 0;

    for (const Row &r : rows) {
        Character pl =
                make_player({.name = "Riser", .kindred = r.kindred | KIN_MALE, .x = ARENA_X + n * 3, .y = ARENA_Y});
        Listener ear(MAXPLAYER - 1 - n);

        n++;
        ear.attach(pl.nr());
        pl->player.rank_bonus = 0;
        pl->points_tot = Ranks::start[3]; /* rank 4 */
        pl.check_new_level();
        const int rank = pl.rank();
        const std::string said = all_told(ear);

        INFO("kindred ", r.kindred);
        CHECK(pl->player.rank_bonus == rank);
        CHECK(pl->hp[ST_PRESET] == r.hp * rank);
        CHECK(pl->end[ST_PRESET] == r.end * rank);
        CHECK(pl->mana[ST_PRESET] == r.mana * rank);
        CHECK(has(said, "You rose 4 levels!"));
        CHECK(has(said, ("You received " + std::to_string(r.hp * rank) + " hitpoints").c_str()));
        pl.check_new_level(); /* the same rank twice gives nothing more */
        CHECK(all_told(ear).empty());
    }
}

TEST_CASE("ranks: one level at a time says so; an NPC or a kindred without a class gets nothing; guards or priests "
          "shout it")
{
    BlankWorld w;
    Character pl = make_player({.name = "Riser", .x = ARENA_X, .y = ARENA_Y});
    Character watcher = make_player({.name = "Watcher", .x = ARENA_X + 3, .y = ARENA_Y});
    Character guard = make_npc({.name = "Guard", .x = ARENA_X + 6, .y = ARENA_Y});
    Character priest = make_npc({.name = "Priest", .x = ARENA_X + 9, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1), heard(MAXPLAYER - 2);

    ear.attach(pl.nr());
    heard.attach(watcher.nr());
    guard->temp = CT_LGUARD;
    priest->temp = CT_PRIEST;

    pl->player.rank_bonus = 2;
    pl->points_tot = Ranks::start[2]; /* rank 3: one above */
    pl.check_new_level();
    CHECK(has(all_told(ear), "You rose a level!"));
    CHECK(has(all_told(heard), "Hear ye, hear ye! Riser has attained the rank of"));

    pl->kindred |= KIN_PURPLE; /* a purple player's rank is shouted by a priest */
    pl->player.rank_bonus = 2;
    pl.check_new_level();
    CHECK(has(all_told(heard), "Hear ye, hear ye! Riser has attained the rank of"));

    Character nobody = make_player({.name = "Classless", .kindred = KIN_MALE, .x = ARENA_X, .y = ARENA_Y + 3});

    nobody->points_tot = Ranks::start[5];
    nobody.check_new_level();
    CHECK(nobody->player.rank_bonus == 0);
    CHECK(nobody->hp[ST_PRESET] == 0);

    Character npc = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y + 6});

    npc->points_tot = Ranks::start[5];
    npc.check_new_level();
    CHECK(npc->hp[ST_PRESET] == 0);

    guard->used = USE_EMPTY; /* with nobody to shout, the player still rises */
    priest->used = USE_EMPTY;
    pl->kindred &= ~KIN_PURPLE;
    pl->player.rank_bonus = 0;
    pl->points_tot = Ranks::start[8];
    pl.check_new_level();
    CHECK(has(all_told(ear), "You rose"));
}

TEST_CASE("a god's slap: five thousand off hit points, endurance and mana that have more than ten thousand")
{
    BlankWorld w;
    Character god = make_player({.name = "God", .x = ARENA_X, .y = ARENA_Y});
    Character victim = make_player({.name = "Victim", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener gear(MAXPLAYER - 1), vear(MAXPLAYER - 2);

    gear.attach(god.nr());
    vear.attach(victim.nr());
    victim->a_hp = 40000;
    victim->a_end = 10000; /* exactly ten thousand: not above */
    victim->a_mana = 10001;
    victim.slap(god);
    CHECK(victim->a_hp == 35000);
    CHECK(victim->a_end == 10000);
    CHECK(victim->a_mana == 5001);
    CHECK(has(all_told(gear), "Slapped "));
    CHECK(has(all_told(vear), "A god reaches down and slaps you in the face."));

    victim.slap(Character()); /* the punishment of a fake line: nobody is told */
    CHECK(victim->a_hp == 30000);
    CHECK_FALSE(has(all_told(gear), "Slapped "));
    CHECK(has(all_told(vear), "slaps you"));
}

TEST_CASE("score: the experience a kill is worth grows with the square root of the victim's points")
{
    BlankWorld w;
    Character c = make_npc({.name = "Prey", .x = ARENA_X, .y = ARENA_Y});

    c->points_tot = 0;
    CHECK(c.score() == 7);
    c->points_tot = 49 * 49;
    CHECK(c.score() == 7 + 49 / 7);
    c->points_tot = 1000000;
    CHECK(c.score() == 1000 / 7 + 7);
}

namespace {

/* two players on plain ground, both followers of the Purple One and of equal rank: they may fight */
struct Players {
    Character a, b;
    Listener ear;

    Players() : ear(MAXPLAYER - 1)
    {
        a = make_player(
                {.name = "Ann", .kindred = KIN_MERCENARY | KIN_FEMALE | KIN_PURPLE, .x = ARENA_X, .y = ARENA_Y});
        b = make_player(
                {.name = "Bob", .kindred = KIN_MERCENARY | KIN_MALE | KIN_PURPLE, .x = ARENA_X + 3, .y = ARENA_Y});
        ear.attach(a.nr());
        a->points_tot = b->points_tot = Ranks::start[7];
    }
};

} // namespace

TEST_CASE("may attack: purple players of near rank may fight each other, and nothing is said")
{
    BlankWorld w;
    Players p;

    CHECK(p.a.may_attack(p.b, true));
    CHECK(p.b.may_attack(p.a, true));
    CHECK(told(p.ear).empty());
    p.b->points_tot = Ranks::start[7 + 3]; /* three ranks apart: still allowed */
    CHECK(p.a.may_attack(p.b, true));
    p.b->points_tot = Ranks::start[7 + 4]; /* four: too many, both ways */
    CHECK_FALSE(p.a.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "The rank difference is too large."));
    CHECK_FALSE(p.b.may_attack(p.a, false));
    CHECK(told(p.ear).empty()); /* asked without a message: none */
}

TEST_CASE("may attack: a player who does not serve the Purple One may not attack players, and may not be attacked")
{
    BlankWorld w;
    Players p;

    p.a->kindred &= ~KIN_PURPLE;
    CHECK_FALSE(p.a.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "You're not a follower of the Purple One."));
    CHECK_FALSE(p.a.may_attack(p.b, false));
    CHECK(told(p.ear).empty());

    p.a->kindred |= KIN_PURPLE;
    p.b->kindred &= ~KIN_PURPLE;
    CHECK_FALSE(p.a.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "You can't attack Bob! He's not a follower of the Purple One."));
    p.a->kindred &= ~KIN_FEMALE;
    p.b->kindred |= KIN_FEMALE;
    CHECK_FALSE(p.a.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "She's not a follower of the Purple One."));
    CHECK_FALSE(p.a.may_attack(p.b, false));
    CHECK(told(p.ear).empty());
}

TEST_CASE("may attack: no fighting where it is forbidden, either one standing on such ground; the arena allows it all")
{
    BlankWorld w;
    Players p;

    p.a->kindred &= ~KIN_PURPLE;
    p.b->kindred &= ~KIN_PURPLE;
    const int ma = XY2M(p.a->x, p.a->y), mb = XY2M(p.b->x, p.b->y);

    CHECK_FALSE(p.a.may_attack(p.b, false));
    Tile(ma)->flags |= MF_ARENA;
    CHECK_FALSE(p.a.may_attack(p.b, false)); /* only one is in the arena */
    Tile(mb)->flags |= MF_ARENA;
    CHECK(p.a.may_attack(p.b, true)); /* both: purple or not, any rank */
    p.b->points_tot = Ranks::start[20];
    CHECK(p.a.may_attack(p.b, true));
    CHECK(told(p.ear).empty());

    Tile(ma)->flags |= MF_NOFIGHT;
    CHECK_FALSE(p.a.may_attack(p.b, true)); /* no fighting wins over the arena */
    CHECK(has(all_told(p.ear), "You can't attack anyone here!"));
    Tile(ma)->flags &= ~MF_NOFIGHT;
    Tile(mb)->flags |= MF_NOFIGHT; /* the victim's ground counts too */
    CHECK_FALSE(p.a.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "You can't attack anyone here!"));
    CHECK_FALSE(p.a.may_attack(p.b, false));
    CHECK(told(p.ear).empty());
}

TEST_CASE("may attack: NPCs attack anyone anywhere, and players may attack NPCs; no such thing as nobody")
{
    BlankWorld w;
    Players p;
    Character npc = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y + 3});

    Tile(XY2M(p.a->x, p.a->y))->flags |= MF_NOFIGHT;
    CHECK(npc.may_attack(p.a, true)); /* a rat bites where it likes */
    CHECK_FALSE(p.a.may_attack(p.b, false));
    Tile(XY2M(p.a->x, p.a->y))->flags &= ~MF_NOFIGHT;
    p.a->kindred &= ~KIN_PURPLE;
    CHECK(p.a.may_attack(npc, true));         /* plain players may fight monsters */
    CHECK(Character().may_attack(p.a, true)); /* someone who is not there is not stopped */
    CHECK(p.a.may_attack(Character(), true));
    CHECK(told(p.ear).empty());
}

TEST_CASE("may attack: a god who is not safe attacks and is attacked by anyone; a safe god is a player like others")
{
    BlankWorld w;
    Players p;

    p.a->kindred &= ~KIN_PURPLE;
    p.b->kindred &= ~KIN_PURPLE;
    p.a->flags |= CF_GOD;
    CHECK(p.a.may_attack(p.b, true));
    p.a->flags |= CF_SAFE;
    CHECK_FALSE(p.a.may_attack(p.b, false));
    p.a->flags &= ~(CF_GOD | CF_SAFE);
    p.b->flags |= CF_GOD;
    CHECK(p.a.may_attack(p.b, true)); /* an unsafe god may be attacked by anyone */
    p.b->flags |= CF_SAFE;
    CHECK_FALSE(p.a.may_attack(p.b, false));
}

TEST_CASE("may attack: a ghost companion fights as its master, and a master gone leaves it free to be attacked")
{
    BlankWorld w;
    Players p;
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X, .y = ARENA_Y + 3});
    Character ghost_b = make_npc({.name = "GhostB", .x = ARENA_X + 3, .y = ARENA_Y + 3});

    ghost->temp = CT_COMPANION;
    ghost->npc_state.master = p.a.nr();
    ghost_b->temp = CT_COMPANION;
    ghost_b->npc_state.master = p.b.nr();

    CHECK(ghost.may_attack(p.b, false)); /* Ann's ghost against Bob: as Ann against Bob */
    CHECK(ghost.may_attack(ghost_b, false));
    p.a->kindred &= ~KIN_PURPLE;
    CHECK_FALSE(ghost.may_attack(p.b, true));
    CHECK(has(all_told(p.ear), "You're not a follower of the Purple One."));
    CHECK_FALSE(ghost.may_attack(ghost_b, false));
    p.a->kindred |= KIN_PURPLE;
    p.b->kindred &= ~KIN_PURPLE;
    CHECK_FALSE(p.a.may_attack(ghost_b, true));                               /* a victim's ghost is its master */
    CHECK(has(all_told(p.ear), "You can't attack Bob! He's not a follower")); /* the master is named, not the ghost */
    ghost_b->npc_state.master = 0;                                            /* no master: nothing to answer to */
    CHECK(p.a.may_attack(ghost_b, true));
    ghost->npc_state.master = 0;
    CHECK(ghost.may_attack(p.b, true));

    ghost->npc_state.master = p.a.nr();
    ghost->npc.die_at = 1000; /* a ghost that dies by itself is not its master's arm */
    p.a->kindred &= ~KIN_PURPLE;
    CHECK(ghost.may_attack(p.b, true));
}

TEST_CASE("remembering attacks between players: who was attacked and when, never in the arena or by or on an NPC")
{
    BlankWorld w;
    Players p;
    Character npc = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y + 3});

    globals()->ticker = 777;
    p.a.remember_pvp(p.b);
    CHECK(p.a->player.attack_time == 777);
    CHECK(p.a->player.attack_victim == p.b.nr());
    CHECK(p.b->player.attack_time == 0);

    p.b.remember_pvp(p.a);
    CHECK(p.b->player.attack_victim == p.a.nr());

    p.a->player.attack_time = 0;
    p.a->player.attack_victim = 0;
    p.a.remember_pvp(p.a); /* nobody attacks himself */
    p.a.remember_pvp(npc);
    npc.remember_pvp(p.a);
    p.a.remember_pvp(Character());
    CHECK(p.a->player.attack_victim == 0);
    p.a->kindred &= ~KIN_PURPLE; /* only the Purple One's own are remembered */
    p.a.remember_pvp(p.b);
    CHECK(p.a->player.attack_victim == 0);
    p.a->kindred |= KIN_PURPLE;
    Tile(XY2M(p.a->x, p.a->y))->flags |= MF_ARENA;
    p.a.remember_pvp(p.b);
    CHECK(p.a->player.attack_victim == 0);
}

TEST_CASE("remembering attacks between players: a ghost's master is the one who attacked, and the one attacked")
{
    BlankWorld w;
    Players p;
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X, .y = ARENA_Y + 3});
    Character ghost_b = make_npc({.name = "GhostB", .x = ARENA_X + 3, .y = ARENA_Y + 3});

    ghost->temp = CT_COMPANION;
    ghost->npc_state.master = p.a.nr();
    ghost_b->temp = CT_COMPANION;
    ghost_b->npc_state.master = p.b.nr();
    globals()->ticker = 500;

    ghost.remember_pvp(ghost_b);
    CHECK(p.a->player.attack_victim == p.b.nr());
    CHECK(p.a->player.attack_time == 500);
    p.a->player.attack_victim = 0;
    ghost.remember_pvp(Character(999)); /* an unused number is nobody */
    CHECK(p.a->player.attack_victim == 0);
    ghost->used = USE_EMPTY;
    ghost.remember_pvp(p.b);
    CHECK(p.a->player.attack_victim == 0); /* a dead ghost remembers nothing */
}

TEST_CASE("a kill: the killer earns the victim's score, a fifth more for each of protect, enhance and bless on it, "
          "unless the victim meditates")
{
    struct Row {
        int spells; /* how many of the three the victim has */
        bool medit;
        int want;
    };
    /* 10000 points: score 21; each spell adds a fifth of what there is: 25, 30, 36 */
    const Row rows[] = {{0, false, 21}, {1, false, 25}, {2, false, 30}, {3, false, 36}, {3, true, 21}};
    for (const Row &r : rows) {
        BlankWorld w;
        Pair p(false, true);
        Listener ear(MAXPLAYER - 1);

        ear.attach(p.cn.nr());
        p.cn->points_tot = p.cn->points = 20000;
        p.co->points_tot = 10000;
        p.co->a_hp = 600;
        p.co->luck = 0;
        p.co->skill[SK_MEDIT][ST_BARE] = r.medit ? 1 : 0;
        const int kinds[] = {SK_PROTECT, SK_ENHANCE, SK_BLESS};

        for (int k = 0; k < r.spells; k++) {
            give_spell(p.co, kinds[k], 1000);
        }
        const int gain = p.cn.scale_exp(p.co.rank(), r.want);
        const int before = p.cn->points_tot;

        p.co.hurt(p.cn, 4, Blow::plain); /* 1000 thousandths: not enough for blow experience, enough to kill */
        INFO("spells ", r.spells, " meditating ", r.medit);
        CHECK(p.cn->points_tot - before == gain);
        CHECK(has(all_told(ear), ("You get " + std::to_string(gain) + " experience points.").c_str()));
    }
}

TEST_CASE("a kill: no experience in the arena, for holy water, for a master, or when the victim was a player")
{
    struct Row {
        const char *what;
        Blow blow;
        bool arena, master, victim_player;
        bool earns;
    };
    const Row rows[] = {{"plain kill", Blow::plain, false, false, false, true},
                        {"in the arena", Blow::plain, true, false, false, false},
                        {"holy water", Blow::holy, false, false, false, false},
                        {"a master", Blow::plain, false, true, false, false},
                        {"a player", Blow::plain, false, false, true, false},
                        {"a blast", Blow::blast, false, false, false, true}};

    for (const Row &r : rows) {
        BlankWorld w;
        Pair p(r.victim_player, !r.master); /* only a player earns for a kill: an NPC's share goes to its master */

        p.cn->points_tot = p.cn->points = 20000;
        p.co->points_tot = 10000;
        p.co->a_hp = 600;
        p.co->luck = 0;
        p.co->skill[SK_MEDIT][ST_BARE] = 0;
        if (r.arena) {
            Tile(XY2M(p.co->x, p.co->y))->flags |= MF_ARENA;
            Tile(XY2M(p.cn->x, p.cn->y))->flags |= MF_ARENA;
        }
        if (r.master) {
            p.cn->npc_state.master = p.co.nr();
        }
        p.co.hurt(p.cn, 8, r.blow);
        INFO(std::string(r.what));
        CHECK((p.cn->points_tot > 20000) == r.earns);
    }
}

TEST_CASE("a killing blow on a lucky player: the gods may save him, halve his luck and send him to his temple")
{
    BlankWorld w;
    Pair p(true);
    Listener ear(MAXPLAYER - 1);
    Character pl = p.co;

    ear.attach(pl.nr());
    pl->temple_x = ARENA_X - 20;
    pl->temple_y = ARENA_Y;
    pl->luck = 10000; /* 5000 + luck is above any roll of 10000 */
    pl->a_hp = 600;
    pl->hp[ST_TOTAL] = 100;
    pl->gold = 5;
    p.cn->points_tot = 1000;
    pl.hurt(p.cn, 4, Blow::plain);

    CHECK(pl->a_hp == 100 * 500);
    CHECK(pl->luck == 5000);
    CHECK(pl->x == ARENA_X - 20);
    CHECK(pl->y == ARENA_Y);
    CHECK(pl->player.times_saved == 1);
    CHECK(pl->gold == 5); /* nothing was lost: he did not die */
    CHECK(has(all_told(ear), "A god reached down and saved you from the killing blow."));
    CHECK_FALSE(pl.has(CF_BODY));
    CHECK(p.cn->points_tot == 1000); /* the killer earned nothing */
}

TEST_CASE("a killing blow on an unlucky player, in the arena or with luck under a hundred, is not stopped")
{
    BlankWorld w;
    struct Row {
        int luck;
        bool arena;
    };
    int n = 0;

    for (const Row &r : {Row{99, false}, Row{10000, true}, Row{-50, false}}) {
        Pair p(true, false, n++);
        Character pl = p.co;

        pl->temple_x = ARENA_X - 20;
        pl->temple_y = ARENA_Y;
        pl->luck = (decltype(pl->luck))r.luck;
        pl->a_hp = 600;
        if (r.arena) {
            Tile(XY2M(pl->x, pl->y))->flags |= MF_ARENA;
        }
        pl.hurt(p.cn, 4, Blow::plain);
        INFO("luck ", r.luck, r.arena ? " in the arena" : "");
        CHECK(pl->player.times_saved == 0);
        CHECK(pl->a_hp == 10000); /* he died, and came back at his temple with ten hit points */
        CHECK(pl->luck <= 0 + std::max(0, r.luck));
    }
}

TEST_CASE("a ghost companion's death: its master loses it; a companion of the one who died is not mentioned")
{
    BlankWorld w;
    Pair p(false, true);
    Character ghost = p.co;
    Character other = make_npc({.name = "Other", .x = ARENA_X, .y = ARENA_Y + 3});

    ghost->temp = CT_COMPANION;
    ghost->npc_state.master = p.cn.nr();
    p.cn->player.companion = ghost.nr();
    other->temp = CT_COMPANION;
    other->npc_state.master = p.cn.nr();
    other.die(Character()); /* a companion the master no longer counts as his: his record stays */
    CHECK(p.cn->player.companion == ghost.nr());
    CHECK(other->npc_state.master == 0);

    ghost.die(p.cn);
    CHECK(p.cn->player.companion == 0);
    CHECK(ghost->npc_state.master == 0);

    Pair q(false, true, 2);
    Character g2 = q.co;

    g2->temp = CT_COMPANION;
    g2->npc_state.master = 0; /* a ghost without a master: nobody to forget it */
    g2.die(Character());
    CHECK(g2.has(CF_BODY));
}

TEST_CASE("a death is told to those near the one who dies, wherever the blow came from")
{
    BlankWorld w;
    Character victim = make_npc({.name = "Rat"}), near = make_player({.name = "Ann", .x = ARENA_X + 3}),
              archer = make_npc({.name = "Bob", .x = ARENA_X + 60});
    Listener ear(MAXPLAYER - 1);

    ear.attach(near.nr());
    victim.hurt(Character(), 5000, Blow::plain); /* a trap: nobody's blow */
    CHECK(has(all_told(ear), "Rat is dead!"));

    Character other = make_npc({.name = "Mouse", .x = ARENA_X + 1});
    other.hurt(archer, 5000, Blow::plain);
    CHECK(has(all_told(ear), "Mouse is dead!"));
}

TEST_CASE("a follower's kill: a shopkeeper's death by a player's follower angers the gods at the player")
{
    BlankWorld w;
    Character master = make_player({.name = "Master", .x = ARENA_X, .y = ARENA_Y});
    Character pet = make_npc({.name = "Pet", .x = ARENA_X + 2, .y = ARENA_Y});
    Character shop = make_npc({.name = "Shopkeeper", .x = ARENA_X + 4, .y = ARENA_Y});
    Character plain = make_npc({.name = "Plain", .x = ARENA_X + 6, .y = ARENA_Y});
    Character loner = make_npc({.name = "Loner", .x = ARENA_X + 8, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(master.nr());
    pet->npc_state.master = master.nr();
    master->luck = 0;
    const Character by = make_npc({.name = "By", .x = ARENA_X, .y = ARENA_Y + 3}); /* hates whoever strikes his kind */

    by->any.group = 9;
    by->any.awake = minutes(1);
    by->npc.protect_template = 4711;
    shop->temp = 4711;
    shop->flags |= CF_INNOCENT;
    plain.die(pet);
    CHECK(master->luck == 0);
    CHECK(master->player.shop_kills == 0);
    shop.die(pet);
    CHECK(has(all_told(ear), "turn your follower into a frog"));
    CHECK(master->player.shop_kills == 1);
    CHECK(master->luck == -100);
    CHECK(shop->corpse.owner == master.nr()); /* the body is the player's */
    tick(2);
    CHECK(by.as_npc().has_enemy(master));

    master->player.shop_kills = 49;
    Character shop2 = make_npc({.name = "Shopkeeper", .x = ARENA_X + 10, .y = ARENA_Y});

    shop2->flags |= CF_INNOCENT;
    shop2.die(pet);
    CHECK(master->luck == -100 - 5000);
    Character shop3 = make_npc({.name = "Shopkeeper", .x = ARENA_X + 12, .y = ARENA_Y});

    shop3->flags |= CF_INNOCENT;
    shop3.die(loner); /* a loner has no master to answer */
    CHECK(master->player.shop_kills == 50);
    loner->npc_state.master = plain.nr(); /* a master who is no player neither */
    Character shop4 = make_npc({.name = "Shopkeeper", .x = ARENA_X + 14, .y = ARENA_Y});

    shop4->flags |= CF_INNOCENT;
    shop4.die(loner);
    CHECK(master->player.shop_kills == 50);
}

TEST_CASE("surround hits: a fighter with the skill also strikes whoever stands beside it and fights it")
{
    BlankWorld w;
    Character a = make_npc({.name = "Surrounded", .skill = 60, .x = ARENA_X, .y = ARENA_Y});
    Character right = make_npc({.name = "Right", .skill = 10, .x = ARENA_X + 1, .y = ARENA_Y});
    Character left = make_npc({.name = "Left", .skill = 10, .x = ARENA_X - 1, .y = ARENA_Y});
    Character below = make_npc({.name = "Below", .skill = 10, .x = ARENA_X, .y = ARENA_Y + 1});
    Character above = make_npc({.name = "Above", .skill = 10, .x = ARENA_X, .y = ARENA_Y - 1});
    Character idle = make_npc({.name = "Idle", .skill = 10, .x = ARENA_X + 3, .y = ARENA_Y});
    Character foes[] = {right, left, below, above};

    a->weapon = 20;
    a->skill[SK_SURROUND][ST_BARE] = 1;
    a->skill[SK_SURROUND][ST_TOTAL] = 200; /* beats the roll against anyone's fighting skill */
    a->dir = DX_RIGHT;
    right->dir = DX_LEFT;
    /* one blow at the one on the right that hits: the damage each of the four takes */
    auto strike = [&](int surround) {
        std::vector<int> taken;

        for (Character f : foes) {
            f->a_hp = HUGE_HP;
            if (f->attack_cn != idle.nr()) {
                f->attack_cn = a.nr();
            }
        }
        a->attack_cn = right.nr();
        next_roll(5);
        a.attack(right, surround);
        for (Character f : foes) {
            taken.push_back((HUGE_HP - f->a_hp) / 250);
        }
        return taken;
    };
    /* without the skill's use (surround 0) only the target is struck */
    const std::vector<int> alone = strike(0);
    const int plain = alone[0] - 20; /* fifty points better: 20 more for the one aimed at */

    REQUIRE(plain > 0);
    CHECK(alone == std::vector<int>{plain + 20, 0, 0, 0});

    /* with it everyone else beside him takes three quarters, without the bonus */
    const int side = plain - plain / 4;

    CHECK(strike(1) == std::vector<int>{plain + 20, side, side, side});
    a->skill[SK_SURROUND][ST_BARE] = 0; /* a bonus to the skill alone is not the skill */
    CHECK(strike(1) == alone);

    /* a neighbour who fights somebody else is left alone; one who is too good for the skill too */
    a->skill[SK_SURROUND][ST_BARE] = 1;
    left->attack_cn = idle.nr();
    below->skill[SK_HAND][ST_TOTAL] = 219; /* 200 and at most 19 */
    CHECK(strike(1) == std::vector<int>{plain + 20, 0, 0, side});
}

TEST_CASE("a player's weapon wears when he hits, his armor when he is hit; an NPC's gear does not")
{
    BlankWorld w;
    Character pl = make_player({.name = "Player", .skill = 60, .x = ARENA_X, .y = ARENA_Y});
    Character npc = make_npc({.name = "Npc", .skill = 60, .x = ARENA_X + 1, .y = ARENA_Y});
    Item sword = wield(pl, IF_WP_SWORD, 60000), npc_sword = wield(npc, IF_WP_SWORD, 60000);
    Item plate = carry(pl, 1, WN_BODY), npc_plate = carry(npc, 1, WN_BODY), shield = carry(pl, 1, WN_LHAND);

    for (Item it : {plate, npc_plate, shield}) {
        it->max_damage = 60000;
    }
    pl->weapon = npc->weapon = 20;
    pl->dir = DX_RIGHT;
    npc->dir = DX_LEFT;
    pl->attack_cn = npc.nr();
    npc->attack_cn = pl.nr();
    srandom(2);
    for (int n = 0; n < 400; n++) {
        pl->a_hp = npc->a_hp = HUGE_HP;
        pl.attack(npc, 0);
        npc.attack(pl, 0);
    }
    CHECK(sword->current_damage > 0); /* the player's sword wears: a quarter of each blow and one */
    CHECK(plate->current_damage > 0); /* his armor wears under the NPC's blows */
    CHECK(npc_sword->current_damage == 0);
    CHECK(npc_plate->current_damage == 0);
    CHECK(shield->current_damage == 0); /* a hand is not armor: the weapon hand and the shield hand are spared */
}

TEST_CASE("a labyrinth keeper's death: the designated killer finishes the part, loses what the labyrinth gave and "
          "stands at the exit")
{
    BlankWorld w;
    Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});
    Character keeper = make_npc({.name = "Keeper", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(killer.nr());
    keeper->flags |= CF_LABKEEPER;
    keeper->npc_state.lab_player = killer.nr();
    keeper->npc_state.lab_number = 2;
    keeper->npc_state.lab_exp = 500;
    keeper->gold = 50;
    carry(keeper, 0, 0);

    Item in_hand = carry(killer, 2, 0), in_pack = carry(killer, 0, 3), worn_one = carry(killer, 1, 4),
         own_item = carry(killer, 0, 4);
    for (Item it : {in_hand, in_pack, worn_one}) {
        it->flags |= IF_LABYDESTROY;
    }
    Item spell = give_spell(killer, SK_BLESS, 1000);

    killer->points_tot = killer->points = 0;
    killer->player.gorge_solved = 1;
    killer->temple_x = killer->temple_y = 10;
    keeper.die(killer);
    const std::string said = all_told(ear);

    CHECK(has(said, "You have solved the 2nd part of the Labyrinth."));
    CHECK(killer->player.gorge_solved == 2);
    CHECK(killer->points_tot == 500);
    CHECK(in_hand->used == USE_EMPTY);
    CHECK(killer.hand().empty());
    CHECK(in_pack->used == USE_EMPTY);
    CHECK(killer->item[3] == 0);
    CHECK(worn_one->used == USE_EMPTY);
    CHECK(killer->worn[4] == 0);
    CHECK(has(said, "Your thing vanished."));
    CHECK(own_item->used != USE_EMPTY); /* what the labyrinth did not give stays */
    CHECK(killer->item[4] == (unsigned)own_item.nr());
    CHECK(spell->used == USE_EMPTY);
    CHECK(killer->spell[0] == 0);
    CHECK(killer->x == 512);
    CHECK(killer->y == 512);
    CHECK(killer->temple_x == 512);
    CHECK(killer->temple_y == 512);
    CHECK(killer->tavern_x == 512);
    CHECK(killer->tavern_y == 512);
    /* the keeper is gone altogether: no body, and what it held with it */
    CHECK(keeper->used == USE_EMPTY);
    CHECK(keeper->gold == 0);
    CHECK(keeper->item[0] == 0);
}

TEST_CASE("a labyrinth keeper's death: a part solved before gives nothing again, and ordinal names run on")
{
    struct Row {
        int part;
        const char *name;
    };
    for (const Row &r : {Row{1, "1st part"}, Row{3, "3rd part"}, Row{4, "4th part"}, Row{9, "9th part"}}) {
        BlankWorld inner;
        Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});
        Character keeper = make_npc({.name = "Keeper", .x = ARENA_X + 2, .y = ARENA_Y});
        Listener ear(MAXPLAYER - 1);

        ear.attach(killer.nr());
        keeper->flags |= CF_LABKEEPER;
        keeper->npc_state.lab_player = killer.nr();
        keeper->npc_state.lab_number = r.part;
        keeper->npc_state.lab_exp = 100;
        killer->player.gorge_solved = 0;
        keeper.die(killer);
        INFO("row: ", r.name);
        CHECK(has(all_told(ear), (std::string("You have solved the ") + r.name).c_str()));
        CHECK(killer->x == 512);
    }

    BlankWorld w;
    Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});
    Character keeper = make_npc({.name = "Keeper", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);

    ear.attach(killer.nr());
    keeper->flags |= CF_LABKEEPER;
    keeper->npc_state.lab_player = killer.nr();
    keeper->npc_state.lab_number = 2;
    keeper->npc_state.lab_exp = 100;
    killer->player.gorge_solved = 2;
    killer->points_tot = 0;
    keeper.die(killer);
    CHECK_FALSE(has(all_told(ear), "You have solved"));
    CHECK(killer->points_tot == 0);
    CHECK(killer->x == 512); /* but he is sent out all the same */
}

TEST_CASE(
        "a labyrinth keeper's death: anyone but the designated killer is told it does not count; a companion's kill is "
        "its master's")
{
    BlankWorld w;
    Character designated = make_player({.name = "Chosen", .x = ARENA_X, .y = ARENA_Y});
    Character other = make_player({.name = "Other", .x = ARENA_X + 3, .y = ARENA_Y});
    Character keeper = make_npc({.name = "Keeper", .x = ARENA_X + 6, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1), chosen_ear(MAXPLAYER - 2);

    ear.attach(other.nr());
    chosen_ear.attach(designated.nr());
    keeper->flags |= CF_LABKEEPER;
    keeper->npc_state.lab_player = designated.nr();
    keeper->npc_state.lab_number = 1;
    keeper->npc_state.lab_exp = 100;
    keeper.die(other);
    CHECK(has(all_told(ear), "this killing does not count, as you're not the designated killer"));
    CHECK(other->x == ARENA_X + 3);
    CHECK(designated->player.gorge_solved == 0);

    Character keeper2 = make_npc({.name = "Keeper", .x = ARENA_X + 9, .y = ARENA_Y});
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 12, .y = ARENA_Y});

    ghost->temp = CT_COMPANION;
    ghost->npc_state.master = designated.nr();
    keeper2->flags |= CF_LABKEEPER;
    keeper2->npc_state.lab_player = designated.nr();
    keeper2->npc_state.lab_number = 1;
    keeper2->npc_state.lab_exp = 100;
    keeper2.die(ghost);
    CHECK(has(all_told(chosen_ear), "Your Companion killed your enemy."));
    CHECK(designated->player.gorge_solved == 1);
    CHECK(designated->x == 512);
    CHECK(std::abs(ghost->x - 512) <= 4); /* the ghost comes along */
    CHECK(std::abs(ghost->y - 512) <= 4);

    Character keeper3 = make_npc({.name = "Keeper", .x = ARENA_X + 15, .y = ARENA_Y});
    Character ghost_of_other = make_npc({.name = "Ghost", .x = ARENA_X + 18, .y = ARENA_Y});

    ghost_of_other->temp = CT_COMPANION;
    ghost_of_other->npc_state.master = other.nr();
    keeper3->flags |= CF_LABKEEPER;
    keeper3->npc_state.lab_player = designated.nr();
    keeper3.die(ghost_of_other);                                     /* somebody else's ghost does not count either */
    CHECK(has(all_told(ear), "not the designated killer") == false); /* ghosts cannot be told */
    CHECK(other->x == ARENA_X + 3);
}

TEST_CASE("a labyrinth keeper's death: the designated killer's own companion goes with him")
{
    BlankWorld w;
    Character killer = make_player({.name = "Killer", .x = ARENA_X, .y = ARENA_Y});
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 3, .y = ARENA_Y});
    Character plain = make_npc({.name = "Plain", .x = ARENA_X + 6, .y = ARENA_Y});
    Character keeper = make_npc({.name = "Keeper", .x = ARENA_X + 9, .y = ARENA_Y});

    ghost->temp = CT_COMPANION;
    ghost->npc_state.master = killer.nr();
    killer->player.companion = ghost.nr();
    keeper->flags |= CF_LABKEEPER;
    keeper->npc_state.lab_player = killer.nr();
    keeper->npc_state.lab_number = 1;
    keeper->npc_state.lab_exp = 1;
    keeper.die(killer);
    CHECK(std::abs(ghost->x - 512) <= 4);
    CHECK(plain->x == ARENA_X + 6);

    Character killer2 = make_player({.name = "Killer2", .x = ARENA_X, .y = ARENA_Y + 10});
    Character keeper2 = make_npc({.name = "Keeper", .x = ARENA_X + 9, .y = ARENA_Y + 10});
    Character npc_companion = make_npc({.name = "NotAGhost", .x = ARENA_X + 3, .y = ARENA_Y + 10});

    killer2->player.companion = npc_companion.nr(); /* a companion that is not a ghost stays */
    keeper2->flags |= CF_LABKEEPER;
    keeper2->npc_state.lab_player = killer2.nr();
    keeper2->npc_state.lab_number = 1;
    keeper2.die(killer2);
    CHECK(npc_companion->x == ARENA_X + 3);
}

TEST_CASE("a death takes what cannot be given along: a lag scroll in the hand or on the body is gone with the dead")
{
    BlankWorld w;
    Pair p(true);
    Character pl = p.co;

    pl->temple_x = ARENA_X - 20;
    pl->temple_y = ARENA_Y;
    Item in_hand = carry(pl, 2, 0, IT_LAGSCROLL), worn = carry(pl, 1, 3, IT_LAGSCROLL);
    Item fine_worn = carry(pl, 1, 4);

    pl.die(p.cn);
    CHECK(in_hand->used == USE_EMPTY);
    CHECK(worn->used == USE_EMPTY);
    CHECK(pl.hand().empty());
    CHECK(pl->worn[3] == 0);
    Character body = body_of(pl);
    REQUIRE(body);
    CHECK(body->worn[3] == 0); /* not even on the body */
    CHECK(body->worn[4] == (unsigned)fine_worn.nr());
    CHECK(body.hand().empty());

    Pair q(true, false, 1); /* what is held, and what the angel keeps: nothing is dropped */
    Character pl2 = q.co;

    pl2->temple_x = ARENA_X - 20;
    pl2->temple_y = ARENA_Y + 3;
    Item held = carry(pl2, 2, 0);
    Item angel = give_spell(pl2, SK_WIMPY, 0);

    angel->power = 400;
    pl2.die(q.cn);
    CHECK(held->carried == (unsigned)pl2.nr());
    CHECK(pl2.hand().holds(held));
}

TEST_CASE("an NPC speaks its canned lines: the right one by kind, with the name filled in, never when shut up")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Talker", .x = ARENA_X, .y = ARENA_Y});
    Character listener = make_player({.name = "Listener", .x = ARENA_X + 2, .y = ARENA_Y});
    Listener ear(MAXPLAYER - 1);
    char victim[] = "Victim";

    ear.attach(listener.nr());
    copy_text(npc->npc.say_kill, "killed %s");
    copy_text(npc->npc.say_enemy, "enemy %s");
    copy_text(npc->npc.say_greeting, "hello %s");
    copy_text(npc->npc.say_death, "dying %s");
    copy_text(npc->npc.say_guard_shout, "guards for %s");
    copy_text(npc->npc.say_rescue, "rescue %s");
    copy_text(npc->npc.say_warning, "careful %s");
    const struct {
        int code;
        const char *text;
    } rows[] = {{SAY_KILL, "killed Victim"},
                {SAY_ENEMY, "enemy Victim"},
                {SAY_GREETING, "hello Victim"},
                {SAY_DEATH, "dying Victim"},
                {SAY_GUARD_SHOUT, "guards for Victim"},
                {SAY_RESCUE, "rescue Victim"},
                {SAY_WARNING, "careful Victim"}};

    for (const auto &r : rows) {
        told(ear);
        npc.as_npc().say_text(r.code, victim);
        INFO("code ", r.code);
        CHECK(has(all_told(ear), r.text));
    }
    told(ear);
    npc.as_npc().say_text(77, victim); /* no such line */
    CHECK(told(ear).empty());
    npc->npc.say_kill[0] = 0; /* nothing to say */
    npc.as_npc().say_text(SAY_KILL, victim);
    CHECK(told(ear).empty());
    npc.as_npc().say_text(SAY_GREETING, victim);
    CHECK_FALSE(told(ear).empty());
    npc->flags |= CF_SHUTUP;
    npc.as_npc().say_text(SAY_GREETING, victim);
    CHECK(told(ear).empty());
    npc->flags &= ~CF_SHUTUP;

    npc->temp = CT_COMPANION; /* a ghost speaks only if it is made talkative (-10) */
    npc->npc.talkative = 0;
    npc.as_npc().say_text(SAY_GREETING, victim);
    CHECK(told(ear).empty());
    npc->npc.talkative = -10;
    npc.as_npc().say_text(SAY_GREETING, victim);
    CHECK(has(all_told(ear), "hello Victim"));
}

TEST_CASE("a god's slap: a stat at exactly ten thousand is left, one above loses five thousand, each on its own")
{
    BlankWorld w;
    Character victim = make_player({.name = "Victim", .x = ARENA_X, .y = ARENA_Y});

    victim->a_hp = 10000;
    victim->a_end = 10001;
    victim->a_mana = 10000;
    victim.slap(Character());
    CHECK(victim->a_hp == 10000);
    CHECK(victim->a_end == 5001);
    CHECK(victim->a_mana == 10000);

    victim->a_hp = 10001;
    victim->a_end = 10000;
    victim->a_mana = 20000;
    victim.slap(Character());
    CHECK(victim->a_hp == 5001);
    CHECK(victim->a_end == 10000);
    CHECK(victim->a_mana == 15000);
}

TEST_CASE("a death cry: the grolm and the gargoyle have their own, everything else its kind's sound")
{
    BlankWorld w;
    Character c = make_npc({.name = "Cry", .x = ARENA_X, .y = ARENA_Y});
    const int plain = c.sound_of(SND_DEATH);

    c->sprite = 2000 + 10 * 1024; /* a grolm's first sprite */
    CHECK(c.death_cry() == 17);
    c->sprite = 2000 + 11 * 1024 - 1;
    CHECK(c.death_cry() == 17);
    c->sprite = 2000 + 16 * 1024;
    CHECK(c.death_cry() == 18);
    c->sprite = 2000 + 17 * 1024 - 1;
    CHECK(c.death_cry() == 18);
    c->sprite = 2000 + 17 * 1024;
    CHECK(c.death_cry() == plain);
    c->sprite = 2000 + 10 * 1024 - 1;
    CHECK(c.death_cry() == plain);
    c->sprite = 2000;
    CHECK(c.death_cry() == plain);
    c->sprite = 1999;
    CHECK(c.death_cry() == plain);
}

TEST_CASE("fleeing: every pursuer's perception counts, in any of the four places, and any of them can be dropped")
{
    BlankWorld w;
    Character runner = make_player({.name = "Runner", .x = ARENA_X, .y = ARENA_Y});
    Character a = make_npc({.name = "A", .x = ARENA_X + 2, .y = ARENA_Y});
    Character b = make_npc({.name = "B", .x = ARENA_X + 4, .y = ARENA_Y});

    for (int slot = 0; slot < 4; slot++) { /* one who hunts someone else drops off wherever he is listed */
        runner->enemy[slot] = a.nr();
        a->current_enemy = runner.nr();
        a->attack_cn = 0;
        runner.can_flee();
        CHECK(runner->enemy[slot] == 0);
        runner->enemy[slot] = a.nr();
        a->current_enemy = 0;
        a->attack_cn = runner.nr();
        runner.can_flee();
        CHECK(runner->enemy[slot] == 0);
    }

    /* perception 100 each: stealth 200 against one is the cap of 18 (19 in 20), against two 15 (16 in 20) */
    a->skill[SK_PERCEPT][ST_TOTAL] = 100;
    b->skill[SK_PERCEPT][ST_TOTAL] = 100;
    runner->skill[SK_STEALTH][ST_TOTAL] = 200;
    for (int pursuers = 1; pursuers <= 2; pursuers++) {
        INFO("pursuers ", pursuers);
        for (int roll = 0; roll < 20; roll++) {
            runner->escape_timer = 0;
            runner->enemy[0] = 0;
            runner->enemy[1] = pursuers == 2 ? b.nr() : 0;
            runner->enemy[2] = 0;
            runner->enemy[3] = a.nr();
            for (Character pursuer : {a, b}) {
                pursuer->current_enemy = runner.nr();
                pursuer->attack_cn = runner.nr();
            }
            next_roll(roll);
            CHECK((runner.can_flee() != 0) == (roll <= (pursuers == 1 ? 18 : 15)));
        }
    }
}

TEST_CASE("experience: a master with the same points as the follower does not change whose rank counts")
{
    BlankWorld w;
    Character master = make_player({.name = "Master", .x = ARENA_X, .y = ARENA_Y});
    Character pet = make_npc({.name = "Pet", .x = ARENA_X + 2, .y = ARENA_Y});

    master->points_tot = Ranks::start[5];
    pet->points_tot = Ranks::start[5];
    pet->npc_state.master = master.nr();
    pet.give_exp(4000, 0, 5);
    CHECK(pet->points_tot == Ranks::start[5] + pet.scale_exp(5, 4000));
}

/* ---- ranks, groups and skills between two characters ---- */

TEST_CASE("ranks: how far apart two are, and who may fight or go in a group with whom: three ranks at most")
{
    BlankWorld w;
    Character a = make_player({.name = "A"}), b = make_player({.name = "B", .x = ARENA_X + 2});

    for (int own = 0; own < RANKS; own += 2) {
        for (int other = 0; other < RANKS; other++) {
            INFO("rank ", own, " and ", other);
            a->points_tot = own ? Ranks::start[own - 1] : 0;
            b->points_tot = other ? Ranks::start[other - 1] : 0;
            REQUIRE(a.rank() == own);
            REQUIRE(b.rank() == other);
            CHECK(a.rank_diff(b) == other - own);
            CHECK(a.abs_rank_diff(b) == abs(other - own));
            CHECK(a.in_attack_range(b) == (abs(other - own) <= 3));
            CHECK(a.in_group_range(b) == (abs(other - own) <= 3));
            CHECK(a.scale_exp(b, 1000) == a.scale_exp(other, 1000));
        }
    }
}

TEST_CASE("ranks: experience from somebody of the same rank is whole, from one below less, from one above up to four "
          "times")
{
    const struct {
        int own, other, percent;
    } rows[] = {{5, 5, 100}, {5, 4, 90},  {5, 3, 80},   {5, 2, 70},   {5, 1, 50}, {5, 0, 33},
                {5, 6, 102}, {5, 9, 116}, {5, 13, 200}, {5, 21, 400}, {23, 0, 1}, {0, 23, 400}};

    for (const auto &r : rows) {
        INFO("rank ", r.own, " from ", r.other);
        CHECK(abs(Ranks::scale_exp(r.own, r.other, 100000) - r.percent * 1000) <= 1);
    }
    CHECK(Ranks::scale_exp(0, 99, 100) == 400);
    CHECK(Ranks::scale_exp(99, 0, 100) == Ranks::scale_exp(24, 0, 100));
}

TEST_CASE("groups: who is on whose list, from its first place to its last")
{
    BlankWorld w;
    Character a = make_player({.name = "A"}), b = make_player({.name = "B", .x = ARENA_X + 2});

    CHECK_FALSE(a.has_in_group(b));
    for (int n : {0, GROUP_MEMBERS - 1}) {
        a->player.group_members[n] = b.nr();
        CHECK(a.has_in_group(b));
        CHECK_FALSE(b.has_in_group(a));
        a->player.group_members[n] = 0;
    }
}

TEST_CASE("fighting skill: the one for the weapon in the right hand, bare hands the better of two")
{
    BlankWorld w;
    Character c = make_player({});
    const struct {
        const char *name;
        unsigned long long flag;
        int skill;
    } rows[] = {{"sword", IF_WP_SWORD, SK_SWORD},
                {"dagger", IF_WP_DAGGER, SK_DAGGER},
                {"axe", IF_WP_AXE, SK_AXE},
                {"staff", IF_WP_STAFF, SK_STAFF},
                {"two-hander", IF_WP_TWOHAND, SK_TWOHAND}};

    for (int k = 0; k < MAXSKILL; k++) {
        c->skill[k][ST_TOTAL] = (unsigned char)(100 + k);
    }
    for (const auto &r : rows) {
        INFO("row: ", r.name);
        carry_item(c, Carried::worn, WN_RHAND, {.name = r.name, .flags = r.flag});
        CHECK(c.fight_skill() == 100 + r.skill);
    }
    c->worn[WN_RHAND] = 0;
    for (auto [hand, karate] : {std::pair{30, 20}, {20, 30}}) {
        c->skill[SK_HAND][ST_TOTAL] = (unsigned char)hand;
        c->skill[SK_KARATE][ST_TOTAL] = (unsigned char)karate;
        CHECK(c.fight_skill() == 30);
    }
}