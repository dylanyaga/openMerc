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
 * What an NPC does by itself: the generic brain's high driver step by step
 * (panic, self-destruct, companions, healing, spells, pace, light, guarding,
 * following, the daylight lamps and the garbage), then its low driver, its
 * answers to what it sees, hears and is given, and the special brains. Every
 * case builds its own world (fixture.h): a character, a few more, the
 * condition, one call of the driver, and what the NPC chose.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <string>

#include "core/server.h"
#include "game/world/calendar.h"
#include "game/world/direction.h"
#include "core/entity.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "core/effects.h"
#include "core/helper.h"
#include "app/game.h"
#include "game/god/god.h"
#include "game/npc/driver.h"
#include "game/npc/lab9.h"
#include "game/actions/action.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/frust.h"
#include "game/npc/brain_data.h"
#include "game/npc/npc.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/brains/unknown_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"
#include "game/items/item_data.h"

#include "Common/spell_visuals.h"
#include "fixture.h"
#include "world_rules.h"
#include "knowledge_fixture.h"

namespace {

using Ints = std::vector<int>;

/* one run of the generic brain's high driver; true when a step chose something */
bool high(Character c)
{
    return npc_brain(NSP_NONE).high(c.as_npc()) != 0;
}

/* one run of the generic brain's low driver, when nothing else needs doing */
void low(Character c)
{
    npc_brain(NSP_NONE).low(c.as_npc());
}

/* an NPC that knows exactly these skills (and no others) */
Character caster(std::initializer_list<int> known, const CharSpec &spec = {})
{
    CharSpec s = spec;

    s.skill = 0;
    Character c = make_npc(s);

    for (int sk : known) {
        c->skill[sk][ST_BARE] = 30;
    }
    c.recompute();
    c->a_hp = c->hp[ST_TOTAL] * 1000;
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    return c;
}

/* the spell is on the character already, with all its time left */
void spell_on(Character c, int sk)
{
    define_item_template(FIXTURE_ITEM_TEMPLATE, {.name = "spell", .flags = 0});
    Item it = Item::create(FIXTURE_ITEM_TEMPLATE);
    REQUIRE(it);
    it->temp = (decltype(it->temp))sk;
    it->power = 1000;
    it->duration = 1000;
    it->active = 1000;
    it->carried = (unsigned)c.nr();
    c->spell[0] = (unsigned)it.nr();
}

/* what the NPC has chosen to cast at whom */
struct Cast {
    int skill, target;
};

Cast cast(Character c)
{
    return {(int)c->skill_nr, (int)c->skill_target1};
}

/* the room around it is lit and it is daylight, so no step of light or lamps interferes */
void bright()
{
    globals()->dlight = 255;
}

} // namespace

TEST_CASE("high driver: a panic from an invisible attacker ends when its time is over, not before")
{
    BlankWorld w;
    Character c = caster({});

    globals()->ticker = 1000;
    c->npc_state.invisible_attack = 1500;
    high(c);
    CHECK(c->npc_state.invisible_attack == 1500);
    globals()->ticker = 1501;
    high(c);
    CHECK(c->npc_state.invisible_attack == 0);
}

TEST_CASE("high driver: a panicking NPC with nobody to fight walks off a few steps in a random direction")
{
    BlankWorld w;
    Character c = caster({});

    globals()->ticker = 1000;
    c->npc_state.invisible_attack = 5000;
    CHECK(high(c));
    CHECK(abs(c->goto_x - c->x) <= 5);
    CHECK(abs(c->goto_y - c->y) <= 5);
    CHECK(c.is_walking());

    /* already walking somewhere: it keeps going */
    c.walk_to(123, 456);
    CHECK_FALSE(high(c));
    CHECK(c->goto_x == 123);
    CHECK(c->goto_y == 456);
}

TEST_CASE("high driver: a summoned NPC vanishes at its time, saying Free; a small value is a wait counted from now")
{
    BlankWorld w;
    Character c = caster({});
    Character other = caster({}, {.name = "Other", .x = ARENA_X + 5});
    Listener ear(MAXPLAYER - 1);

    ear.attach(make_player({.name = "Bystander", .x = ARENA_X + 2}).nr());
    globals()->ticker = 20000;
    c->npc.die_at = 20100;
    CHECK_FALSE(high(c));
    CHECK(c->used == USE_ACTIVE);
    globals()->ticker = 20101;
    CHECK(high(c));
    CHECK(c->used == USE_EMPTY);
    CHECK(Tile::at(ARENA_X, ARENA_Y)->ch == 0u);
    CHECK(has(all_told(ear), "Free!"));

    /* a value under fifteen minutes is a delay set by the administration: it counts from the moment it is seen */
    globals()->ticker = 50000;
    other->npc.die_at = 100;
    CHECK_FALSE(high(other));
    CHECK(other->npc.die_at == 50100);
    globals()->ticker = 50101;
    CHECK(high(other));
    CHECK(other->used == USE_EMPTY);
}

TEST_CASE("a turn: an NPC whose time is up goes nowhere any more")
{
    for (const bool ghost : {false, true}) { /* one summoned for a while, or a companion without a master */
        INFO("ghost ", ghost);
        BlankWorld w;
        Character c = caster({});

        globals()->ticker = 50000;
        if (ghost) {
            c->temp = CT_COMPANION;
        } else {
            c->npc.die_at = 49999;
        }
        c->dir = DX_RIGHT;
        c.walk_to(ARENA_X + 5, ARENA_Y);
        c.follow_orders();
        CHECK(c->used == (ghost ? USE_ACTIVE : USE_EMPTY));
        CHECK(c.is_body() == ghost);
        CHECK(Tile::at(ARENA_X + 1, ARENA_Y)->to_ch == 0);
        CHECK(broken_tiles().empty());
    }
}

TEST_CASE("high driver: a self-destructing NPC drops what it carried and the enemies who fought it forget it")
{
    BlankWorld w;
    Character c = caster({});
    Character enemy = make_player({.name = "Enemy", .x = ARENA_X + 3});
    Item loot = carry_item(c, Carried::pack, 0);

    enemy->enemy[2] = (unsigned short)c.nr();
    enemy->enemy[3] = (unsigned short)enemy.nr();
    c->npc.die_at = minutes(15) + 10;
    globals()->ticker = minutes(15) + 11;
    CHECK(high(c));
    CHECK(loot->used == USE_EMPTY);
    CHECK(enemy->enemy[2] == 0);
    CHECK(enemy->enemy[3] == (unsigned short)enemy.nr()); /* only the one that is gone */
}

TEST_CASE("high driver: a ghost companion whose master does not have it as his companion is killed for a bad master")
{
    BlankWorld w;
    define_char_template(CT_COMPANION, {.name = "Ghost"});
    Character master = make_player({.name = "Master"});
    Character ghost = Character::create(CT_COMPANION, 0);

    REQUIRE(ghost);
    REQUIRE(ghost.place_at(ARENA_X + 2, ARENA_Y));
    ghost->npc_state.master = (unsigned short)master.nr();
    ghost->npc_state.no_see_master_time = globals()->ticker + 1000;
    master->player.companion = 0;
    CHECK(high(ghost));
    CHECK(ghost.is_body());

    /* a master that does not exist at all */
    Character orphan = Character::create(CT_COMPANION, 0);

    REQUIRE(orphan);
    REQUIRE(orphan.place_at(ARENA_X + 4, ARENA_Y));
    orphan->npc_state.master = 0;
    CHECK(high(orphan));
    CHECK(orphan.is_body());
}

TEST_CASE(
        "high driver: a ghost companion that its master has not seen for too long goes, and costs him a point of luck")
{
    BlankWorld w;
    define_char_template(CT_COMPANION, {.name = "Ghost"});
    Character master = make_player({.name = "Master"});
    Character ghost = Character::create(CT_COMPANION, 0);

    REQUIRE(ghost);
    REQUIRE(ghost.place_at(ARENA_X + 2, ARENA_Y));
    ghost->npc_state.master = (unsigned short)master.nr();
    master->player.companion = (unsigned short)ghost.nr();
    master->luck = 3;
    globals()->ticker = 1000;
    ghost->npc_state.no_see_master_time = 1000; /* not past: still waiting */
    CHECK_FALSE(high(ghost));
    CHECK(ghost->used == USE_ACTIVE);
    CHECK(master->luck == 3);
    globals()->ticker = 1001;
    CHECK(high(ghost));
    CHECK(ghost.is_body());
    CHECK(master->luck == 2);
}

TEST_CASE("high driver: a companion that has a time of its own to die at is not checked for its master")
{
    BlankWorld w;
    define_char_template(CT_COMPANION, {.name = "Ghost"});
    Character ghost = Character::create(CT_COMPANION, 0);

    REQUIRE(ghost);
    REQUIRE(ghost.place_at(ARENA_X + 2, ARENA_Y));
    ghost->npc_state.master = 0;
    ghost->npc.die_at = minutes(30);
    globals()->ticker = 10;
    CHECK_FALSE(high(ghost));
    CHECK(ghost->used == USE_ACTIVE);
}

TEST_CASE(
        "high driver: a hurt NPC heals itself when it knows how, below sixty per cent of its hit points, and only then")
{
    BlankWorld w;
    Character c = caster({SK_HEAL});

    c->a_hp = c->hp[ST_TOTAL] * 600; /* exactly at the line: not yet */
    CHECK_FALSE(high(c));
    c->a_hp = c->hp[ST_TOTAL] * 600 - 1;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_HEAL);
    CHECK(cast(c).target == c.nr());

    Character ignorant = caster({}, {.name = "Plain", .x = ARENA_X + 3});

    ignorant->a_hp = 1000;
    CHECK_FALSE(high(ignorant));
}

TEST_CASE("high driver: casting needs the mana, a body is never a target, and neither is a character who is stoned or "
          "magic-proof")
{
    BlankWorld w;
    Character c = caster({SK_HEAL});

    c->a_hp = 1000;
    c->a_mana = 0;
    CHECK_FALSE(high(c));
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    c->flags |= CF_NOMAGIC;
    CHECK_FALSE(high(c));
    c->flags &= ~CF_NOMAGIC;
    c->flags |= CF_STONED;
    CHECK_FALSE(high(c));
    c->flags &= ~CF_STONED;
    CHECK(high(c));
}

TEST_CASE("high driver: a spell already on the target and not yet half over is not cast again, nor one already queued")
{
    BlankWorld w;
    Character c = caster({SK_HEAL});

    c->a_hp = 1000;
    c->any.queued_spells = (decltype(c->any.queued_spells))~0u; /* every spell is already waiting to be cast on it */
    CHECK_FALSE(high(c));
    c->any.queued_spells = 0;
    CHECK(high(c));
    CHECK(c->any.queued_spells != 0); /* and now this one is queued */
    c->skill_nr = 0;
    CHECK_FALSE(high(c));
}

TEST_CASE("high driver: a garbage collector that holds something destroys it when it is damaged, shop-only or not for "
          "donating")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.garbage = 1;
    Item broken = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE | IF_DONATE});

    broken->damage_state = 2;
    high(c);
    CHECK(broken->used == USE_EMPTY);
    CHECK(c.hand().empty());

    Item shop = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE | IF_DONATE | IF_SHOPDESTROY});

    high(c);
    CHECK(shop->used == USE_EMPTY);
    CHECK(c.hand().empty());

    Item plain = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE});

    high(c);
    CHECK(plain->used == USE_EMPTY);
    CHECK(c.hand().empty());
}

TEST_CASE("high driver: a garbage collector donates a whole item to the temple it was told, made good as new, from its "
          "hand or its last slot")
{
    BlankWorld w;
    Character c = caster({});
    Character d = caster({}, {.name = "Second", .x = ARENA_X + 10});

    c->npc.garbage = 1; /* the Temple of Skua */
    d->npc.garbage = 2; /* the Temple of the Purple One */
    Item gift = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE | IF_DONATE});

    gift->current_age[0] = 7;
    gift->current_age[1] = 8;
    gift->current_damage = 9;
    high(c);
    CHECK(gift->used == USE_ACTIVE);
    CHECK(c.hand().empty());
    CHECK(gift->carried == 0u);
    CHECK(abs(gift->x - 497) <= 3);
    CHECK(abs(gift->y - 512) <= 3);
    CHECK(gift->current_age[0] == 0);
    CHECK(gift->current_age[1] == 0);
    CHECK(gift->current_damage == 0u);

    Item last = carry_item(d, Carried::pack, 39, {.flags = IF_TAKE | IF_DONATE});

    last->current_damage = 5;
    high(d);
    CHECK(last->used == USE_ACTIVE);
    CHECK(d->item[39] == 0u);
    CHECK(abs(last->x - 560) <= 3);
    CHECK(abs(last->y - 542) <= 3);
    CHECK(last->current_damage == 0u);
}

TEST_CASE("high driver: a garbage collector destroys a damaged thing in its last slot too, and the slot is empty then")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.garbage = 1;
    Item broken = carry_item(c, Carried::pack, MAXINV - 1, {.flags = IF_TAKE | IF_DONATE});

    broken->damage_state = 2;
    high(c);
    CHECK(broken->used == USE_EMPTY);
    CHECK(c->item[MAXINV - 1] == 0u);
}

TEST_CASE("high driver: a character who is not a garbage collector keeps what it holds")
{
    BlankWorld w;
    Character c = caster({});
    Item gift = carry_item(c, Carried::hand, 0, {.flags = IF_TAKE | IF_DONATE});

    gift->damage_state = 3;
    high(c);
    CHECK(gift->used == USE_ACTIVE);
    CHECK(c.hand().holds(gift));
}

TEST_CASE("high driver: with mana to spare and the skill of meditation, it keeps its own spells up, one at a time, in "
          "the order bless, protect, magic shield, enhance")
{
    BlankWorld w;
    Character c = caster({SK_MEDIT, SK_BLESS, SK_PROTECT, SK_MSHIELD, SK_ENHANCE}, {.mana = 80});

    /* a quarter of the mana: nothing */
    c->a_mana = c->mana[ST_TOTAL] * 250;
    CHECK_FALSE(high(c));
    /* above 85 per cent but not 75000 in all: no bless at first; protect */
    c->a_mana = c->mana[ST_TOTAL] * 860;
    INFO("mana ", c->mana[ST_TOTAL]);
    REQUIRE(c->a_mana <= 75000);
    CHECK(high(c));
    CHECK(cast(c).skill == SK_PROTECT);
    c->any.queued_spells = 0;
    c->skill_nr = 0;
    c->skill[SK_PROTECT][ST_BARE] = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_MSHIELD);
    c->any.queued_spells = 0;
    c->skill[SK_MSHIELD][ST_BARE] = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_ENHANCE);
    c->any.queued_spells = 0;
    c->skill[SK_ENHANCE][ST_BARE] = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLESS); /* last of all, when there is no mana over 75000 */
}

TEST_CASE("high driver: with more than 75000 mana the NPC blesses itself first")
{
    BlankWorld w;
    Character c = caster({SK_MEDIT, SK_BLESS, SK_PROTECT}, {.mana = 200});

    c->a_mana = 190000;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLESS);
}

TEST_CASE("high driver: without the skill of meditation, no spells on itself however much mana it has")
{
    BlankWorld w;
    Character c = caster({SK_BLESS, SK_PROTECT}, {.mana = 200});

    c->a_mana = 190000;
    CHECK_FALSE(high(c));
    c->skill[SK_MEDIT][ST_BARE] = 1;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLESS);
}

TEST_CASE("high driver: the pace: a job of priority above one runs, one of exactly one walks fast, anything else "
          "walks, all while it has the endurance")
{
    BlankWorld w;
    Character c = caster({});

    c->a_end = 20000;
    c->npc_state.job_priority = 2;
    high(c);
    CHECK(c->mode == 2);
    c->npc_state.job_priority = 1;
    high(c);
    CHECK(c->mode == 1);
    c->npc_state.job_priority = 0;
    high(c);
    CHECK(c->mode == 0);
    c->npc_state.job_priority = 2;
    c->a_end = 10000; /* exactly ten: tired, so no running */
    high(c);
    CHECK(c->mode == 0);
    c->a_end = 10001;
    high(c);
    CHECK(c->mode == 2);
}

TEST_CASE("high driver: in the dark, an NPC that makes light casts it on itself unless its job matters more")
{
    BlankWorld w;
    Character c = caster({SK_LIGHT});

    globals()->dlight = 0;
    c->npc.make_light = 2;
    c->npc_state.job_priority = 1;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_LIGHT);
    CHECK(cast(c).target == c.nr());

    c->any.queued_spells = 0;
    c->skill_nr = 0;
    c->npc_state.job_priority = 2; /* not more than the job */
    CHECK_FALSE(high(c));

    c->npc_state.job_priority = 1;
    bright(); /* daylight */
    CHECK_FALSE(high(c));

    globals()->dlight = 0;
    Tile::at(ARENA_X, ARENA_Y)->light = 20; /* a lamp is near enough */
    CHECK_FALSE(high(c));
}

TEST_CASE("high driver: an NPC with a master heals him when he is under sixty per cent, whoever is in the way")
{
    BlankWorld w;
    Character master = make_player({.name = "Master", .x = ARENA_X + 4});
    Character c = caster({SK_HEAL});

    c->npc_state.master = (unsigned short)master.nr();
    master->a_hp = master->hp[ST_TOTAL] * 600;
    CHECK_FALSE(high(c));
    master->a_hp = master->hp[ST_TOTAL] * 600 - 1;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_HEAL);
    CHECK(cast(c).target == master.nr());
}

TEST_CASE("high driver: helping a hurt friend: bless itself first when it can pay for it, then heal him when under "
          "sixty per cent")
{
    BlankWorld w;
    Character buddy = make_npc({.name = "Buddy", .x = ARENA_X + 4});
    Character c = caster({SK_BLESS, SK_HEAL, SK_PROTECT, SK_ENHANCE}, {.mana = 400});

    c->npc_state.friend_hurt = (unsigned short)buddy.nr();
    buddy->a_hp = buddy->hp[ST_TOTAL] * 600 - 1;
    CHECK(high(c)); /* mana 400000 > twice the bless and the others' costs */
    CHECK(cast(c).skill == SK_BLESS);
    CHECK(cast(c).target == c.nr());

    c->any.queued_spells = 0;
    c->a_mana = 90000; /* a bless would leave too little for the friend's own spells */
    c->skill_nr = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_HEAL);
    CHECK(cast(c).target == buddy.nr());
}

TEST_CASE(
        "high driver: a friend who cannot cast protect, enhance and bless on it gets them from the NPC, one at a time")
{
    BlankWorld w;
    Character buddy = caster({}, {.name = "Buddy", .x = ARENA_X + 4});
    Character c = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.mana = 100});

    c->npc_state.friend_hurt = (unsigned short)buddy.nr();
    c->a_mana = 40000; /* and the bless it could cast on itself is on it already */
    spell_on(c, SK_BLESS);
    CHECK(high(c));
    CHECK(cast(c).skill == SK_PROTECT);
    CHECK(cast(c).target == buddy.nr());
    c->any.queued_spells = 0;
    buddy->any.queued_spells = 0;
    c->skill[SK_PROTECT][ST_BARE] = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_ENHANCE);
    buddy->any.queued_spells = 0;
    c->skill[SK_ENHANCE][ST_BARE] = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLESS);
    CHECK(cast(c).target == buddy.nr());
}

TEST_CASE("high driver: a friend who can cast those spells on the NPC himself is left to do it, and the NPC stops "
          "caring about him")
{
    BlankWorld w;
    Character buddy = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.name = "Buddy", .mana = 400, .x = ARENA_X + 4});
    Character c = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.mana = 100});

    c->npc_state.friend_hurt = (unsigned short)buddy.nr();
    c->a_mana = 30000;
    CHECK_FALSE(high(c));
    CHECK(c->npc_state.friend_hurt == 0);
}

TEST_CASE("high driver: a friend who is losing a fight has his enemy blasted, when it is the NPC's enemy too")
{
    BlankWorld w;
    Character enemy = make_player({.name = "Enemy", .x = ARENA_X + 8});
    Character buddy = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.name = "Buddy", .mana = 400, .x = ARENA_X + 4});
    Character c = caster({SK_BLAST, SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.mana = 100});

    c->npc_state.friend_hurt = (unsigned short)buddy.nr();
    buddy->attack_cn = (unsigned short)enemy.nr();
    buddy->a_hp = buddy->hp[ST_TOTAL] * 650 - 1;
    c->a_mana = 30000;
    CHECK_FALSE(high(c)); /* the enemy is not its enemy */
    c->npc_state.friend_hurt = (unsigned short)buddy.nr();
    c->npc_state.enemies[0] = enemy.nr() | (enemy.identity() << 16);
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLAST);
    CHECK(cast(c).target == enemy.nr());
}

TEST_CASE("high driver: fighting, it blasts a foe when it is losing; it does not when it has the upper hand, unless by "
          "a one in ten chance")
{
    BlankWorld w;
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});
    Character c = caster({SK_BLAST}, {.mana = 100});

    c->skill[SK_BLAST][ST_BARE] = 120;
    c.recompute();
    c->weapon = 200; /* strong enough to hurt without magic */
    c->attack_cn = (unsigned short)foe.nr();
    c->a_hp = c->hp[ST_TOTAL] * 600; /* healthy enough: only the chance can make it blast */
    int blasts = 0;

    for (int i = 0; i < 300; i++) {
        c->skill_nr = 0;
        c->any.queued_spells = 0;
        foe->any.queued_spells = 0;
        if (high(c)) {
            blasts++;
        }
    }
    CHECK(blasts > 5);
    CHECK(blasts < 80);

    c->a_hp = c->hp[ST_TOTAL] * 600 - 1;
    for (int i = 0; i < 20; i++) {
        c->skill_nr = 0;
        c->any.queued_spells = 0;
        foe->any.queued_spells = 0;
        CHECK(high(c));
        CHECK(cast(c).skill == SK_BLAST);
    }
}

TEST_CASE("high driver: the fight spells in turn: stun, bless with mana to spare, protect, magic shield, enhance, "
          "bless, curse, ghost, blast")
{
    BlankWorld w;
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});
    Character c = caster({SK_STUN, SK_BLESS, SK_PROTECT, SK_MSHIELD, SK_ENHANCE, SK_CURSE, SK_GHOST}, {.mana = 200});
    const int order[] = {SK_STUN, SK_BLESS, SK_PROTECT, SK_MSHIELD, SK_ENHANCE, SK_CURSE, SK_GHOST};

    for (int sk : {SK_STUN, SK_BLESS, SK_PROTECT, SK_MSHIELD, SK_ENHANCE, SK_CURSE, SK_GHOST}) {
        c->skill[sk][ST_BARE] = 100;
    }
    c.recompute();
    c->attack_cn = (unsigned short)foe.nr();
    globals()->ticker = 10000;
    c->npc_state.ghost_time = 0;
    c->npc_state.stun_time = 0;
    for (int sk : order) {
        INFO("expecting ", sk);
        c->a_mana = 190000;
        c->skill_nr = 0;
        c->any.queued_spells = 0;
        foe->any.queued_spells = 0;
        REQUIRE(high(c));
        CHECK(cast(c).skill == sk);
        c->skill[sk][ST_BARE] = 0; /* the next one */
    }
    CHECK(c->npc_state.stun_time > globals()->ticker); /* it waits before stunning again */
    CHECK(c->npc_state.ghost_time == globals()->ticker);
}

TEST_CASE("high driver: a foe it cannot hurt with its weapon is blasted at once, whatever its health")
{
    BlankWorld w;
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});
    Character c = caster({SK_BLAST}, {.mana = 100});

    c->skill[SK_BLAST][ST_BARE] = 120;
    c.recompute();
    c->weapon = 0;
    foe->armor = 400;
    c->attack_cn = (unsigned short)foe.nr();
    c->a_hp = c->hp[ST_TOTAL] * 1000;
    int times = 0;

    for (int i = 0; i < 5; i++) {
        c->skill_nr = 0;
        c->any.queued_spells = 0;
        foe->any.queued_spells = 0;
        if (high(c)) {
            times++;
        }
    }
    CHECK(times == 0); /* the foe's armor is beyond what its blast skill can beat */
    foe->armor = 20;
    c->skill_nr = 0;
    CHECK(high(c));
    CHECK(cast(c).skill == SK_BLAST);
}

/* a character who is walking to (x, y) in direction dir, as someone behind it sees it */
static void walking(Character leader, int x, int y, int dir)
{
    leader->tox = (unsigned short)x;
    leader->toy = (unsigned short)y;
    leader->dir = (unsigned char)dir;
}

TEST_CASE("following: the follower walks to the tile two behind where the leader is going, by the leader's direction")
{
    struct Row {
        int dir, dx, dy;
    };
    const Row rows[] = {
            {DX_UP, 0, 2},     {DX_DOWN, 0, -2},     {DX_LEFT, 2, 0},     {DX_RIGHT, -2, 0},
            {DX_LEFTUP, 2, 2}, {DX_LEFTDOWN, 2, -2}, {DX_RIGHTUP, -2, 2}, {DX_RIGHTDOWN, -2, -2},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Character leader = make_player({.name = "Leader", .x = ARENA_X + 10, .y = ARENA_Y + 10});
        Character c = make_npc({.name = "Follower", .x = ARENA_X + 15, .y = ARENA_Y + 15});

        INFO("direction ", r.dir);
        walking(leader, ARENA_X + 10, ARENA_Y + 10, r.dir);
        CHECK(c.follow_step(leader));
        CHECK(c->goto_x == ARENA_X + 10 + r.dx);
        CHECK(c->goto_y == ARENA_Y + 10 + r.dy);
    }
}

TEST_CASE("following: nobody to follow: a number out of range, a leader near the edge of the map, one it cannot see")
{
    BlankWorld w;
    Character leader = make_player({.name = "Leader", .x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character c = make_npc({.name = "Follower", .x = ARENA_X, .y = ARENA_Y});

    CHECK_FALSE(c.follow_step(Character()));
    walking(leader, 4, ARENA_Y, DX_UP);
    CHECK_FALSE(c.follow_step(leader));
    walking(leader, MAPX - 5, ARENA_Y, DX_UP);
    CHECK_FALSE(c.follow_step(leader));
    walking(leader, ARENA_X, 4, DX_UP);
    CHECK_FALSE(c.follow_step(leader));
    walking(leader, ARENA_X, MAPY - 5, DX_UP);
    CHECK_FALSE(c.follow_step(leader));

    /* out of sight: far beyond what it can see */
    Character far = make_player({.name = "Far", .x = ARENA_X + 90, .y = ARENA_Y});

    walking(far, ARENA_X + 90, ARENA_Y, DX_UP);
    CHECK_FALSE(c.follow_step(far));
    CHECK_FALSE(c.is_walking());
}

TEST_CASE("following: a ghost companion follows its master even out of sight")
{
    BlankWorld w;
    define_char_template(CT_COMPANION, {.name = "Ghost"});
    Character master = make_player({.name = "Master", .x = ARENA_X + 90, .y = ARENA_Y});
    Character ghost = Character::create(CT_COMPANION, 0);

    REQUIRE(ghost);
    REQUIRE(ghost.place_at(ARENA_X, ARENA_Y));
    ghost->npc_state.master = (unsigned short)master.nr();
    walking(master, ARENA_X + 90, ARENA_Y, DX_UP);
    CHECK(ghost.follow_step(master));
    CHECK(ghost->goto_x == ARENA_X + 90);
    CHECK(ghost->goto_y == ARENA_Y + 2);
}

TEST_CASE("following: when the tile behind is taken it takes the next free one around it, and when none is free it "
          "does nothing")
{
    BlankWorld w;
    Character leader = make_player({.name = "Leader", .x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character c = make_npc({.name = "Follower", .x = ARENA_X + 15, .y = ARENA_Y + 15});
    const int bx = ARENA_X + 10, by = ARENA_Y + 12; /* two behind a leader walking up */

    walking(leader, ARENA_X + 10, ARENA_Y + 10, DX_UP);
    /* a wall of items that block movement on the tile and around it, one by one in the order the code tries */
    const int order[][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    int n = 0;

    for (const auto &o : order) {
        INFO("blocked ", n);
        CHECK(c.follow_step(leader));
        CHECK(c->goto_x == bx + o[0]);
        CHECK(c->goto_y == by + o[1]);
        c.stop_walking();
        Tile::at(bx + o[0], by + o[1])->flags |= MF_MOVEBLOCK;
        n++;
    }
    CHECK_FALSE(c.follow_step(leader));
    CHECK_FALSE(c.is_walking());
}

TEST_CASE("following: standing where it should, it turns to face as the leader does, then idles")
{
    BlankWorld w;
    Character leader = make_player({.name = "Leader", .x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character c = make_npc({.name = "Follower", .x = ARENA_X + 10, .y = ARENA_Y + 12});
    struct Row {
        int dir, tx, ty;
    };
    const Row rows[] = {
            {DX_UP, 0, -1},      {DX_DOWN, 0, 1},      {DX_LEFT, -1, 0},    {DX_RIGHT, 1, 0},
            {DX_LEFTUP, -1, -1}, {DX_LEFTDOWN, -1, 1}, {DX_RIGHTUP, 1, -1}, {DX_RIGHTDOWN, 1, 1},
    };

    for (const Row &r : rows) {
        INFO("direction ", r.dir);
        /* stand where the leader's wake is for this direction: two behind */
        leader->tox = ARENA_X + 10;
        leader->toy = ARENA_Y + 10;
        leader->dir = (unsigned char)r.dir;
        int bx = ARENA_X + 10 +
                 (r.dir == DX_LEFT || r.dir == DX_LEFTUP || r.dir == DX_LEFTDOWN      ? 2
                  : r.dir == DX_RIGHT || r.dir == DX_RIGHTUP || r.dir == DX_RIGHTDOWN ? -2
                                                                                      : 0);
        int by = ARENA_Y + 10 +
                 (r.dir == DX_UP || r.dir == DX_LEFTUP || r.dir == DX_RIGHTUP         ? 2
                  : r.dir == DX_DOWN || r.dir == DX_LEFTDOWN || r.dir == DX_RIGHTDOWN ? -2
                                                                                      : 0);

        game().map.remove(c);
        REQUIRE(c.place_at(bx, by));
        c->dir = (unsigned char)(r.dir == DX_UP ? DX_DOWN : DX_UP);
        CHECK(c.follow_step(leader));
        CHECK(c->misc_action == DR_TURN);
        CHECK(c->misc_target1 == bx + r.tx);
        CHECK(c->misc_target2 == by + r.ty);
        c->dir = (unsigned char)r.dir;
        CHECK(c.follow_step(leader));
        CHECK(c->misc_action == DR_IDLE);
    }
}

TEST_CASE("high driver: an NPC following someone walks after them and runs when they are far, walks when near; it is "
          "quiet while fighting")
{
    BlankWorld w;
    Character leader = make_player({.name = "Leader", .x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character c = make_npc({.name = "Follower", .x = ARENA_X + 15, .y = ARENA_Y + 15});

    walking(leader, ARENA_X + 10, ARENA_Y + 10, DX_UP);
    c->npc_state.follow_target = (unsigned short)leader.nr();
    CHECK(high(c));
    CHECK(c->goto_x == ARENA_X + 10);
    CHECK(c->goto_y == ARENA_Y + 12);

    CHECK(c->npc_state.job_priority == 2); /* |515 - 510| + |515 - 510| = 10: far, so it hurries */
    c.stop_walking();

    /* nine tiles away along the row is far too */
    Character row = make_player({.name = "Row", .x = ARENA_X + 19, .y = ARENA_Y + 9});

    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 10, ARENA_Y + 9));
    walking(row, ARENA_X + 19, ARENA_Y + 9, DX_UP);
    c->npc_state.follow_target = (unsigned short)row.nr();
    CHECK(high(c));
    CHECK(c->npc_state.job_priority == 2);

    c.stop_walking();
    row->x = ARENA_X + 13; /* near */
    walking(row, ARENA_X + 13, ARENA_Y + 9, DX_UP);
    CHECK(high(c));
    CHECK(c->npc_state.job_priority == 1);

    c.stop_walking();
    c->attack_cn = (unsigned short)leader.nr();
    CHECK_FALSE(high(c));
}

TEST_CASE("high driver: a daylight keeper switches its lamp on when it is dark and off when it is light, whichever "
          "lamp is nearest in the scan")
{
    BlankWorld w;
    Character c = caster({});
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 3, .y = ARENA_Y + 2});

    c->npc.daylight = FIXTURE_ITEM_TEMPLATE;
    globals()->dlight = 199;
    c.walk_to(5, ARENA_Y);
    CHECK(high(c));
    CHECK(c->misc_action == DR_USE);
    CHECK(c->misc_target1 == ARENA_X + 3);
    CHECK(c->misc_target2 == ARENA_Y + 2);
    CHECK_FALSE(c.is_walking());
    CHECK(c->npc_state.job_priority == 1);

    c->misc_action = DR_IDLE;
    globals()->dlight = 200; /* exactly 200: neither dark nor light */
    CHECK_FALSE(high(c));
    globals()->dlight = 201; /* light and the lamp is off: leave it */
    CHECK_FALSE(high(c));
    lamp->active = 1;
    CHECK(high(c)); /* light and the lamp is on: off with it */
    CHECK(c->misc_action == DR_USE);

    c->misc_action = DR_IDLE;
    globals()->dlight = 100;
    CHECK_FALSE(high(c)); /* dark and the lamp is on: leave it */
}

TEST_CASE("high driver: a lamp under a roof is lit by day and never put out; one with a roof over the NPC does not "
          "matter")
{
    BlankWorld w;
    Character c = caster({});
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 3, .y = ARENA_Y});

    c->npc.daylight = FIXTURE_ITEM_TEMPLATE;
    Tile::at(ARENA_X + 3, ARENA_Y)->flags |= MF_INDOORS;
    globals()->dlight = 255;
    CHECK(high(c)); /* bright out, but the lamp stands indoors and is off */
    CHECK(c->misc_action == DR_USE);
    c->misc_action = DR_IDLE;
    lamp->active = 1;
    CHECK_FALSE(high(c)); /* indoors and on: stays so, whatever the sun */
}

TEST_CASE("high driver: an NPC busy using something or picking something up does not look around")
{
    BlankWorld w;
    Character c = caster({});
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 3, .y = ARENA_Y});

    c->npc.daylight = FIXTURE_ITEM_TEMPLATE;
    globals()->dlight = 10;
    c->misc_action = DR_USE;
    c->misc_target1 = 1;
    CHECK_FALSE(high(c));
    CHECK(c->misc_target1 == 1);

    Item stuff = make_item({.name = "stuff", .x = ARENA_X + 1, .y = ARENA_Y + 4});
    Character g = caster({}, {.name = "Sweeper", .x = ARENA_X + 20});

    REQUIRE(stuff);
    g->npc.garbage = 1;
    g->misc_action = DR_PICKUP;
    CHECK_FALSE(high(g));
    g->misc_action = DR_USE;
    CHECK_FALSE(high(g));
    CHECK(lamp->used == USE_ACTIVE);
}

TEST_CASE("high driver: the scan covers eight tiles each way, the far edge not included")
{
    struct Row {
        int dx, dy;
        bool seen;
    };
    const Row rows[] = {{8, 0, false}, {7, 0, true}, {-8, 0, true}, {-9, 0, false},
                        {0, 8, false}, {0, 7, true}, {0, -8, true}, {0, -9, false}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = caster({});
        Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + r.dx, .y = ARENA_Y + r.dy});

        INFO("offset ", r.dx, ",", r.dy);
        REQUIRE(lamp);
        c->npc.daylight = FIXTURE_ITEM_TEMPLATE;
        globals()->dlight = 10;
        CHECK(high(c) == r.seen);
    }
}

TEST_CASE("high driver: a garbage collector goes for a loose item it can reach and see, as long as it is not a red "
          "flower")
{
    BlankWorld w;
    define_item_template(IT_REDFLOWER, {.name = "flower"});
    Character c = caster({});
    Item stuff = make_item({.name = "stuff", .x = ARENA_X + 3, .y = ARENA_Y + 1});

    c->npc.garbage = 1;
    c.walk_to(9, ARENA_Y);
    CHECK(high(c));
    CHECK(c->misc_action == DR_PICKUP);
    CHECK(c->misc_target1 == ARENA_X + 3);
    CHECK(c->misc_target2 == ARENA_Y + 1);
    CHECK_FALSE(c.is_walking());
    CHECK(c->npc_state.job_priority == 1);

    /* not something that cannot be taken */
    c->misc_action = DR_IDLE;
    stuff->flags &= ~IF_TAKE;
    CHECK_FALSE(high(c));
    /* nor a flower, which it puts on graves itself */
    stuff->flags |= IF_TAKE;
    stuff->temp = IT_REDFLOWER;
    CHECK_FALSE(high(c));
}

TEST_CASE("high driver: a garbage collector without a lamp to look after picks up what was made from no template, and "
          "does not take it for one")
{
    BlankWorld w;
    Character c = caster({});
    Item stone = make_item({.name = "soulstone", .x = ARENA_X + 3, .y = ARENA_Y + 1});

    c->npc.garbage = 1;
    stone->temp = 0;
    globals()->dlight = 150; /* a lamp would have to be lit now, and it still sees the stone */
    CHECK(high(c));
    CHECK(c->misc_action == DR_PICKUP);
    CHECK(c->misc_target1 == ARENA_X + 3);
    CHECK(c->misc_target2 == ARENA_Y + 1);
}

TEST_CASE(
        "high driver: a garbage collector does not go for what is indoors when it is outdoors, or the other way round")
{
    BlankWorld w;
    Character c = caster({});
    Item stuff = make_item({.name = "stuff", .x = ARENA_X + 3, .y = ARENA_Y + 1});

    c->npc.garbage = 1;
    Tile::at(ARENA_X + 3, ARENA_Y + 1)->flags |= MF_INDOORS;
    Tile::at(ARENA_X, ARENA_Y)->flags |= MF_INDOORS;
    game().map.add_light(ARENA_X + 3, ARENA_Y + 1, 100); /* a lamp makes it seen under a roof */
    CHECK(high(c));                                      /* both indoors */
    c->misc_action = DR_IDLE;
    Tile::at(ARENA_X, ARENA_Y)->flags &= ~MF_INDOORS;
    CHECK_FALSE(high(c)); /* it is outdoors, the thing is not */
    REQUIRE(stuff);
}

TEST_CASE("high driver: a garbage collector does not go for what it cannot walk to or cannot see")
{
    for (unsigned long long wall : {0ull, (unsigned long long)MF_MOVEBLOCK, (unsigned long long)MF_SIGHTBLOCK}) {
        BlankWorld w;
        Character c = caster({});

        INFO("wall of ", wall);
        make_item({.name = "stuff", .x = ARENA_X + 4, .y = ARENA_Y});
        c->npc.garbage = 1;
        for (int y = ARENA_Y - 12; y <= ARENA_Y + 12; y++) {
            Tile::at(ARENA_X + 2, y)->flags |= wall;
        }
        CHECK(high(c) == (wall == 0));
    }
}

TEST_CASE("high driver: a garbage collector puts a red flower on a grave when the tile beside it is free")
{
    BlankWorld w;
    define_item_template(IT_REDFLOWER, {.name = "flower"});
    Character c = caster({});
    Item grave = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X + 3, .y = ARENA_Y});

    c->npc.garbage = 1;
    CHECK(high(c));
    CHECK(c->misc_action == DR_DROP);
    CHECK(c->misc_target1 == ARENA_X + 4);
    CHECK(c->misc_target2 == ARENA_Y);
    CHECK(c.hand().item());
    CHECK(c.hand().item()->temp == IT_REDFLOWER);
    CHECK(holds_well(c));
    CHECK(c->npc_state.job_priority == 1);
    REQUIRE(grave);

    /* the tile beside it is taken by something: no flower */
    Character d = caster({}, {.name = "Other", .x = ARENA_X + 20});
    Item grave2 = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = ARENA_X + 23, .y = ARENA_Y});
    Item blocker = make_item({.name = "rock", .flags = 0, .x = ARENA_X + 24, .y = ARENA_Y});

    d->npc.garbage = 1;
    CHECK_FALSE(high(d));
    CHECK(d.hand().empty());
    REQUIRE(grave2);
    REQUIRE(blocker);
}

TEST_CASE("orders: an order code nobody knows is logged and turned into idling")
{
    BlankWorld w;
    Character c = caster({});

    c->misc_action = 250;
    c.follow_orders();
    CHECK(c->misc_action == DR_IDLE);
}

TEST_CASE("orders: using a slot with nothing in it fails the action and clears the request")
{
    BlankWorld w;
    Character c = caster({});

    c->use_nr = 1;
    c.follow_orders();
    CHECK(c->use_nr == 0);
    CHECK(c->last_action == ERR_FAILED);

    c->last_action = 0;
    c->use_nr = MAXWORN + 3;
    c.follow_orders();
    CHECK(c->use_nr == 0);
    CHECK(c->last_action == ERR_FAILED);
}

TEST_CASE("orders: using a slot uses the thing there, worn or in the pack")
{
    BlankWorld w;
    Character c = caster({});
    const ItemSpec lamp = {.name = "lamp", .flags = IF_TAKE | IF_USE | IF_USEACTIVATE};
    Item worn = carry_item(c, Carried::worn, WN_LHAND, lamp), packed = carry_item(c, Carried::pack, 3, lamp);

    for (Item it : {worn, packed}) {
        it->duration = 100;
    }
    c->use_nr = WN_LHAND;
    c.follow_orders();
    CHECK(worn->active == 100u);
    CHECK(packed->active == 0u);
    CHECK(c->use_nr == 0);
    c->use_nr = MAXWORN + 3;
    c.follow_orders();
    CHECK(packed->active == 100u);
    CHECK(c->use_nr == 0);
}

TEST_CASE("low driver: a success resets the frustration, a failure adds to it, anything else leaves it")
{
    BlankWorld w;
    Character c = caster({});

    c->npc_state.frustration = 7;
    c->last_action = ERR_FAILED;
    low(c);
    CHECK(c->npc_state.frustration == 8);
    c->last_action = ERR_NONE;
    low(c);
    CHECK(c->npc_state.frustration == 8);
    c->last_action = ERR_SUCCESS;
    low(c);
    CHECK(c->npc_state.frustration == 0);
}

TEST_CASE("low driver: after a call for help it goes to where the shout came from, for two minutes, hurrying")
{
    BlankWorld w;
    Character c = caster({});
    const int pos = (ARENA_Y + 4) * MAPX + ARENA_X + 6;

    globals()->ticker = 10000;
    c->npc_state.shout_pos = pos;
    c->npc_state.shout_time = 10000 - minutes(2) + 1;
    low(c);
    CHECK(c->goto_x == ARENA_X + 6 + frust_x(globals()->ticker));
    CHECK(c->goto_y == ARENA_Y + 4 + frust_y(globals()->ticker));
    CHECK(c->npc_state.job_priority == 2);

    c.stop_walking();
    c->npc_state.shout_time = 10000 - minutes(2); /* exactly two minutes: over */
    low(c);
    CHECK_FALSE(c.is_walking());

    c->npc_state.shout_time = 0; /* never shouted */
    low(c);
    CHECK_FALSE(c.is_walking());
    c->npc_state.shout_time = 9999;
    c->npc_state.shout_pos = 0; /* nowhere to go */
    low(c);
    CHECK_FALSE(c.is_walking());
}

TEST_CASE("low driver: it goes to where it last saw an enemy for half a minute, at the offset its frustration gives")
{
    BlankWorld w;
    Character c = caster({});
    const int pos = (ARENA_Y + 5) * MAPX + ARENA_X + 2;

    globals()->ticker = 5000;
    c->npc_state.enemy_pos = pos;
    c->npc_state.enemy_pos_time = 5000 - seconds(30) + 1;
    c->npc_state.frustration = 3;
    low(c);
    CHECK(c->goto_x == ARENA_X + 2 + frust_x(3));
    CHECK(c->goto_y == ARENA_Y + 5 + frust_y(3));

    c.stop_walking();
    c->npc_state.enemy_pos_time = 5000 - seconds(30);
    low(c);
    CHECK_FALSE(c.is_walking());
    c->npc_state.enemy_pos_time = 0;
    low(c);
    CHECK_FALSE(c.is_walking());
}

TEST_CASE("low driver: when hurt below three quarters it rests: nothing below that is done")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.rest_pos = (ARENA_Y + 4) * MAPX + ARENA_X + 4;
    c->a_hp = c->hp[ST_TOTAL] * 750 - 1;
    low(c);
    CHECK_FALSE(c.is_walking()); /* too tired to walk back */
    c->a_hp = c->hp[ST_TOTAL] * 750;
    low(c);
    CHECK(c->goto_x == ARENA_X + 4);
}

TEST_CASE("low driver: it closes a door of its own when it is open and nobody is in it or beside it")
{
    BlankWorld w;
    Character c = caster({});
    Item door = make_item({.name = "door", .flags = IF_USE, .x = ARENA_X + 6, .y = ARENA_Y + 6});
    const int m = (ARENA_Y + 6) * MAPX + ARENA_X + 6;

    c->npc.doors_to_close[1] = m;
    door->active = 1;
    CHECK_FALSE(c->misc_action == DR_USE);
    low(c);
    CHECK(c->misc_action == DR_USE);
    CHECK(c->misc_target1 == ARENA_X + 6);
    CHECK(c->misc_target2 == ARENA_Y + 6);
    CHECK(c->npc_state.job_priority == 1);

    /* closed already */
    c->misc_action = DR_IDLE;
    door->active = 0;
    low(c);
    CHECK(c->misc_action == DR_IDLE);
}

TEST_CASE("low driver: a door is not closed with anybody on it or on the tiles next to it, in the four directions")
{
    const int off[][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    for (const auto &o : off) {
        BlankWorld w;
        Character c = caster({});
        Item door = make_item({.name = "door", .flags = IF_USE, .x = ARENA_X + 6, .y = ARENA_Y + 6});
        Character other = make_player({.name = "Other", .x = ARENA_X + 6 + o[0], .y = ARENA_Y + 6 + o[1]});

        INFO("beside at ", o[0], ",", o[1]);
        c->npc.doors_to_close[0] = (ARENA_Y + 6) * MAPX + ARENA_X + 6;
        door->active = 1;
        low(c);
        CHECK(c->misc_action != DR_USE);
        REQUIRE(other);
    }
}

TEST_CASE("low driver: a character about to step onto the door's tile counts as standing there")
{
    BlankWorld w;
    Character c = caster({});
    Item door = make_item({.name = "door", .flags = IF_USE, .x = ARENA_X + 6, .y = ARENA_Y + 6});

    c->npc.doors_to_close[0] = (ARENA_Y + 6) * MAPX + ARENA_X + 6;
    door->active = 1;
    Tile::at(ARENA_X + 6, ARENA_Y + 6)->to_ch = 99;
    low(c);
    CHECK(c->misc_action != DR_USE);
}

TEST_CASE("low driver: it lights the lamps it keeps, the first one that is off")
{
    BlankWorld w;
    Character c = caster({});
    Item on = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 6, .y = ARENA_Y + 6});
    Item off = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 8, .y = ARENA_Y + 6});

    on->active = 1;
    c->npc.lights_to_keep[0] = (ARENA_Y + 6) * MAPX + ARENA_X + 6;
    c->npc.lights_to_keep[1] = (ARENA_Y + 6) * MAPX + ARENA_X + 8;
    low(c);
    CHECK(c->misc_action == DR_USE);
    CHECK(c->misc_target1 == ARENA_X + 8);
    CHECK(c->misc_target2 == ARENA_Y + 6);
    CHECK(c->npc_state.job_priority == 1);

    /* none to light: a lamp tile beyond the map is ignored, an empty tile too */
    c->misc_action = DR_IDLE;
    off->active = 1;
    c->npc.lights_to_keep[2] = MAPX * MAPY;
    c->npc.lights_to_keep[3] = (ARENA_Y + 20) * MAPX + ARENA_X;
    low(c);
    CHECK(c->misc_action == DR_IDLE);
}

TEST_CASE("low driver: a patrol goes to the first stop, then the next one after it has got near")
{
    BlankWorld w;
    Character c = caster({});
    const int a = (ARENA_Y + 10) * MAPX + ARENA_X + 10, b = (ARENA_Y + 10) * MAPX + ARENA_X + 20;

    c->npc.patrol_stops[0] = a;
    c->npc.patrol_stops[1] = b;
    low(c);
    CHECK(c->goto_x == ARENA_X + 10);
    CHECK(c->goto_y == ARENA_Y + 10);
    CHECK(c->npc_state.job_priority == 0);
    CHECK(c->npc_state.next_stop == 0);

    /* near the stop (less than four tiles): on to the next */
    c.stop_walking();
    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 9, ARENA_Y + 10));
    low(c);
    CHECK(c->npc_state.next_stop == 1);
    CHECK_FALSE(c.is_walking());
    low(c);
    CHECK(c->goto_x == ARENA_X + 20);

    /* after the last one, back to the first */
    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 21, ARENA_Y + 10));
    c.stop_walking();
    low(c);
    CHECK(c->npc_state.next_stop == 0);
}

TEST_CASE("low driver: at a stop it rests as long as the patrol says, and not at all without a rest time")
{
    BlankWorld w;
    Character c = caster({});
    const int a = (ARENA_Y + 10) * MAPX + ARENA_X + 10, b = (ARENA_Y + 10) * MAPX + ARENA_X + 30;

    globals()->ticker = 1000;
    c->npc.patrol_stops[0] = a;
    c->npc.patrol_stops[1] = b;
    c->npc.patrol_rest = 50;
    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 10, ARENA_Y + 10));
    low(c);
    CHECK(c->npc.rest_time == 1050);
    CHECK(c->npc_state.next_stop == 1);

    /* resting: nothing else is done */
    c.stop_walking();
    globals()->ticker = 1049;
    low(c);
    CHECK_FALSE(c.is_walking());
    CHECK(c->npc_state.next_stop == 1);
    globals()->ticker = 1050;
    low(c);
    CHECK(c->goto_x == ARENA_X + 30);
}

TEST_CASE(
        "low driver: a stop it cannot reach after many failures is given up, with no rest, and the count starts again")
{
    BlankWorld w;
    Character c = caster({});
    const int a = (ARENA_Y + 10) * MAPX + ARENA_X + 30;

    c->npc.patrol_stops[0] = a;
    c->npc.patrol_stops[1] = (ARENA_Y + 10) * MAPX + ARENA_X + 40;
    c->npc.patrol_rest = 99;
    c->npc_state.frustration = 21;
    c->last_action = ERR_NONE;
    low(c);
    CHECK(c->npc_state.next_stop == 1);
    CHECK(c->npc_state.frustration == 0);
    CHECK(c->npc.rest_time == 0);
}

TEST_CASE("low driver: a stop number outside the list begins at the first; the list ending in a zero starts over there")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.patrol_stops[0] = (ARENA_Y + 10) * MAPX + ARENA_X + 10;
    c->npc.patrol_stops[1] = (ARENA_Y + 10) * MAPX + ARENA_X + 20;
    c->npc_state.next_stop = 77;
    low(c);
    CHECK(c->npc_state.next_stop == 0);
    CHECK(c->goto_x == ARENA_X + 10);

    /* at the last used stop, the zero after it wraps to the start */
    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 20, ARENA_Y + 10));
    c->npc_state.next_stop = 1;
    low(c);
    CHECK(c->npc_state.next_stop == 0);
}

TEST_CASE("low driver: a random walker picks a spot near itself, then waits its random-walk time before the next")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.random_walk = 3;
    for (int round = 0; round < 6; round++) {
        c.stop_walking();
        c->npc_state.elapsed = 0;
        low(c);
        CHECK(abs(c->goto_x - c->x) <= 5);
        CHECK(abs(c->goto_y - c->y) <= 5);
        CHECK(c->npc_state.elapsed == 3);
        CHECK(c->npc_state.job_priority == 0);
    }

    /* waiting: the count goes down, nothing is chosen */
    c.stop_walking();
    low(c);
    CHECK(c->npc_state.elapsed == 2);
    CHECK_FALSE(c.is_walking());
}

TEST_CASE("low driver: a random walker goes only where it can stand and get to; finding nothing in five tries it stays")
{
    BlankWorld w;
    Character c = caster({});
    int went = 0, stayed = 0;

    /* a room of three by three, free tiles outside it too: one side of the wall is as near as the other */
    for (int d = -2; d <= 2; d++) {
        for (auto [dx, dy] : {std::pair{d, -2}, {d, 2}, {-2, d}, {2, d}}) {
            Tile::at(ARENA_X + dx, ARENA_Y + dy)->flags |= MF_MOVEBLOCK;
        }
    }
    c->npc.random_walk = 3;
    for (int seed = 1; seed <= 200; seed++) {
        srandom(seed);
        c.stop_walking();
        c->npc_state.elapsed = 0;
        low(c);
        if (c.is_walking()) {
            went++;
            CHECK(abs(c->goto_x - c->x) <= 1);
            CHECK(abs(c->goto_y - c->y) <= 1);
            const bool own = c->goto_x == c->x && c->goto_y == c->y;
            CHECK_FALSE(own);
        } else {
            stayed++;
        }
    }
    CHECK(went > 0);
    CHECK(stayed > 0);
}

TEST_CASE("low driver: a random walker at the map's edge stays on the map")
{
    for (auto [x, y] : {std::pair{ARENA_X, MAPY - 2}, {MAPX - 2, ARENA_Y}, {ARENA_X, 1}, {1, ARENA_Y}}) {
        INFO("at ", x, ",", y);
        BlankWorld w;
        Character c = caster({}, {.x = x, .y = y});
        int last_row = 0, last_column = 0, outside = 0;

        c->npc.random_walk = 3;
        for (int seed = 1; seed <= 2000; seed++) {
            srandom(seed);
            c.stop_walking();
            c->npc_state.elapsed = 0;
            low(c);
            if (c.is_walking()) { /* (it may find nothing) */
                outside += c->goto_x < 1 || c->goto_x >= MAPX || c->goto_y < 1 || c->goto_y >= MAPY;
                last_row += c->goto_y == MAPY - 1;
                last_column += c->goto_x == MAPX - 1;
            }
        }
        CHECK(outside == 0);
        CHECK((last_row > 0) == (y == MAPY - 2)); /* the outermost row and column are as good as any */
        CHECK((last_column > 0) == (x == MAPX - 2));
    }
}

TEST_CASE("low driver: a random walker too far from its place goes back there, or to a free tile beside it")
{
    BlankWorld w;
    Character c = caster({}, {.x = ARENA_X + 30, .y = ARENA_Y + 30});
    const int rx = ARENA_X, ry = ARENA_Y;

    c->npc.random_walk = 2;
    c->npc.random_walk_distance = 3;
    c->npc.rest_pos = ry * MAPX + rx;
    c->npc_state.elapsed = 0;
    low(c);
    CHECK(c->goto_x == rx);
    CHECK(c->goto_y == ry);

    /* its place is blocked: the tile to the right, then the left, then below, then above */
    const int tries[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    Tile::at(rx, ry)->flags |= MF_MOVEBLOCK;
    for (const auto &t : tries) {
        c->npc_state.elapsed = 0;
        c.stop_walking();
        low(c);
        CHECK(c->goto_x == rx + t[0]);
        CHECK(c->goto_y == ry + t[1]);
        Tile::at(rx + t[0], ry + t[1])->flags |= MF_MOVEBLOCK;
    }
    c->npc_state.elapsed = 0;
    c.stop_walking();
    low(c);
    CHECK_FALSE(c.is_walking()); /* nowhere free: it stays */
}

TEST_CASE("low driver: it walks to its resting place and faces its direction there")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.rest_pos = (ARENA_Y + 5) * MAPX + ARENA_X + 5;
    c->npc_state.frustration = 0;
    low(c);
    CHECK(c->goto_x == ARENA_X + 5);
    CHECK(c->goto_y == ARENA_Y + 5);
    CHECK(c->npc_state.job_priority == 0);

    /* with some frustration, the offset around the place */
    c.stop_walking();
    c->npc_state.frustration = 1;
    low(c);
    CHECK(c->goto_x == ARENA_X + 5 + frust_x(1));
    CHECK(c->goto_y == ARENA_Y + 5 + frust_y(1));
}

TEST_CASE("low driver: at its place it turns to face the rest direction, and idles when that is no direction")
{
    struct Row {
        int dir, tx, ty;
    };
    const Row rows[] = {{DX_UP, 0, -1},      {DX_DOWN, 0, 1},      {DX_LEFT, -1, 0},    {DX_RIGHT, 1, 0},
                        {DX_LEFTUP, -1, -1}, {DX_LEFTDOWN, -1, 1}, {DX_RIGHTUP, 1, -1}, {DX_RIGHTDOWN, 1, 1}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = caster({});

        INFO("direction ", r.dir);
        c->npc.rest_pos = ARENA_Y * MAPX + ARENA_X;
        c->npc.rest_dir = (unsigned char)r.dir;
        c->dir = (unsigned char)(r.dir == DX_UP ? DX_DOWN : DX_UP);
        low(c);
        CHECK(c->misc_action == DR_TURN);
        CHECK(c->misc_target1 == ARENA_X + r.tx);
        CHECK(c->misc_target2 == ARENA_Y + r.ty);
        CHECK_FALSE(c.is_walking());
    }

    BlankWorld w;
    Character c = caster({});

    c->npc.rest_pos = ARENA_Y * MAPX + ARENA_X;
    c->npc.rest_dir = 42; /* not a direction */
    c->dir = DX_UP;
    low(c);
    CHECK(c->misc_action == DR_IDLE);
    c->misc_action = DR_USE;
    c->dir = c->npc.rest_dir; /* facing it already: nothing to do */
    low(c);
    CHECK(c->misc_action == DR_USE);
}

TEST_CASE("low driver: every five minutes the people it greeted are forgotten")
{
    BlankWorld w;
    Character c = caster({});

    globals()->ticker = 10 * minutes(5);
    c->npc_state.greet_time = globals()->ticker - minutes(5) - 1;
    c->npc_state.talked_to[0] = 9;
    c->npc_state.talked_to[1] = 8;
    low(c);
    CHECK(c->npc_state.talked_to[0] == 1);
    CHECK(c->npc_state.talked_to[1] == 1);
    CHECK(c->npc_state.greet_time == globals()->ticker);

    c->npc_state.talked_to[0] = 9;
    globals()->ticker += minutes(5); /* exactly five minutes: not yet */
    low(c);
    CHECK(c->npc_state.talked_to[0] == 9);
    globals()->ticker++;
    low(c);
    CHECK(c->npc_state.talked_to[0] == 1);
}

namespace {

/* Shiva's five candles (the tiles are built into the code) and her room */
const int candle_tiles[5][2] = {{446, 347}, {450, 351}, {457, 348}, {457, 340}, {449, 340}};

Character shiva()
{
    Character c = caster({}, {.name = "Shiva", .mana = 1000, .x = 452, .y = 343});

    c->npc.special_sub = NSS_SHIVA;
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    return c;
}

void shiva_summons_defined()
{
    for (int k = 0; k < 5; k++) {
        define_char_template(CT_SHIVA1ST + k, {.name = "Summon"});
    }
}

int monsters_of_group(int group)
{
    int n = 0;

    for (Character c : Character::all()) {
        if (c->used == USE_ACTIVE && !c.has(CF_BODY | CF_RESPAWN) && c->any.group == group) {
            n++;
        }
    }
    return n;
}

} // namespace

TEST_CASE(
        "Shiva: with her mana at or under nine tenths nothing happens; above it every idle moment costs her a hundred")
{
    BlankWorld w;
    Character c = shiva();

    c->a_mana = c->mana[ST_TOTAL] * 900;
    low(c);
    CHECK(c->a_mana == c->mana[ST_TOTAL] * 900);
    c->a_mana++;
    const int before = c->a_mana;

    low(c);
    CHECK(c->a_mana == before - 100000);
}

TEST_CASE("Shiva: an unlit candle brings a monster of hers for each, near her room, at a hundred mana each, and she "
          "says the words")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();

    for (int k : {0, 2, 4}) {
        make_item({.name = "candle", .flags = 0, .x = candle_tiles[k][0], .y = candle_tiles[k][1]});
    }
    Listener ear(MAXPLAYER - 1);

    ear.attach(make_player({.name = "Bystander", .x = c->x + 2, .y = c->y}).nr());
    told(ear);
    const int before = c->a_mana;

    low(c);
    CHECK(monsters_of_group(0) >= 3);
    int summons = 0;

    for (Character m : Character::all()) {
        if (m->used == USE_ACTIVE && !strcmp(m->name, "Summon")) {
            summons++;
            CHECK(abs(m->x - 452) <= 4);
            CHECK(abs(m->y - 345) <= 4);
            CHECK(pictures(m) == Ints{SPELL_VISUAL_GHOST}); /* it appears as a ghost companion does */
        }
    }
    CHECK(summons == 3);
    CHECK(c->a_mana == before - 3 * 100000 - 100000);
    CHECK(pictures(c) == Ints{SPELL_VISUAL_GHOST | SPELL_VISUAL_CASTER});
    CHECK(has(all_told(ear), "Khuzak gurawin duskar!"));
}

TEST_CASE("Shiva: no more monsters when fifteen of her group are about already")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();

    make_item({.name = "candle", .flags = 0, .x = candle_tiles[0][0], .y = candle_tiles[0][1]});
    for (int k = 0; k < 15; k++) {
        Character m = make_npc({.name = "Minion", .x = 420 + k, .y = 330});

        m->any.group = 27;
    }
    const int before = c->a_mana;

    low(c);
    CHECK(c->a_mana == before - 100000);
    int summons = 0;

    for (Character m : Character::all()) {
        summons += m->used == USE_ACTIVE && !strcmp(m->name, "Summon");
    }
    CHECK(summons == 0);
}

TEST_CASE("Shiva: bodies and respawning monsters of her group are not counted")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();

    make_item({.name = "candle", .flags = 0, .x = candle_tiles[0][0], .y = candle_tiles[0][1]});
    for (int k = 0; k < 15; k++) {
        Character m = make_npc({.name = "Minion", .x = 420 + k, .y = 330});

        m->any.group = 27;
        m->flags |= k % 2 ? CF_BODY : CF_RESPAWN;
    }
    low(c);
    int summons = 0;

    for (Character m : Character::all()) {
        summons += m->used == USE_ACTIVE && !strcmp(m->name, "Summon");
    }
    CHECK(summons == 1);
}

TEST_CASE("Shiva: a candle that is lit is relit by her in the early hours once in ten days, at eight hundred mana, "
          "instead of anything else")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();
    Item candle = make_item({.name = "candle", .flags = 0, .x = candle_tiles[1][0], .y = candle_tiles[1][1]});

    candle->active = 1;
    globals()->mdtime = 1000;
    globals()->mdyear = 3;
    globals()->mdday = MD_YEAR - 5;
    const int today = 3 * MD_YEAR + MD_YEAR - 5;
    c->npc_state.candle_day = today - 1;
    Listener ear(MAXPLAYER - 1);

    ear.attach(make_player({.name = "Bystander", .x = c->x + 2, .y = c->y}).nr());
    told(ear);
    const int before = c->a_mana;

    low(c);
    CHECK(candle->active == 0);
    CHECK(pictures(c) == Ints{SPELL_VISUAL_PROTECT | SPELL_VISUAL_CASTER});
    CHECK(pictures_at(candle->x, candle->y) == Ints{SPELL_VISUAL_CANDLE});
    CHECK(has(all_told(ear), "Shirak ishagur gorweran dulak!"));
    CHECK(c->npc_state.candle_day == today + 9);
    CHECK(c->a_mana == before - 800000);

    /* not again for nine days, and then again, though a new year has begun */
    globals()->mdyear = 4;
    for (int day : {4, 5}) {
        INFO("day of the new year ", day);
        globals()->mdday = day;
        candle->active = 1;
        c->a_mana = before;
        low(c);
        CHECK(candle->active == (day == 4));
        CHECK(c->a_mana == before - (day == 4 ? 100000 : 800000));
    }
}

TEST_CASE("Shiva: no relighting after the early hours or on the day it was done")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();
    Item candle = make_item({.name = "candle", .flags = 0, .x = candle_tiles[1][0], .y = candle_tiles[1][1]});

    candle->active = 1;
    globals()->mdtime = 2001;
    globals()->mdday = 20;
    c->npc_state.candle_day = 0;
    low(c);
    CHECK(candle->active == 1);
    globals()->mdtime = 2000;
    c->npc_state.candle_day = globals()->mdyear * MD_YEAR + 20; /* today */
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    low(c);
    CHECK(candle->active == 1);
}

namespace {

/* an evil NPC beside a grave on its right, and the body the grave belongs to */
struct Grave {
    BlankWorld w;
    Character npc, body;
    Item grave;

    /* a plain item: no requirements or bonuses, value only */
    static Item thing(int placement, int value, unsigned long long flags = IF_TAKE)
    {
        define_item_template(
                FIXTURE_ITEM_TEMPLATE,
                {.name = "thing", .flags = flags, .value = (unsigned)value, .placement = (unsigned short)placement});
        Item it = Item::create(FIXTURE_ITEM_TEMPLATE);

        REQUIRE(it);
        return it;
    }

    Grave()
    {
        define_item_template(IT_TOMBSTONE, {.name = "tombstone", .flags = 0, .driver = IDR_TOMB});
        npc = caster({}, {.name = "Looter", .alignment = -50});
        body = caster({}, {.name = "Dead", .x = ARENA_X + 30});
        npc->dir = DX_RIGHT;
        npc->flags |= CF_ISLOOTING;
        globals()->flags |= GF_LOOTING;
        grave = Item::create(IT_TOMBSTONE);
        REQUIRE(grave);
        TombData(grave).set_body((unsigned)body.nr());
        REQUIRE(grave.drop_at(ARENA_X + 1, ARENA_Y));
    }
    void wear(Character c, int slot, Item it)
    {
        c->worn[slot] = (unsigned)it.nr();
        it->carried = (unsigned)c.nr();
    }
    void loot()
    {
        low(npc);
    }
    /* the last count backpack slots taken by worthless items */
    void fill_backpack(int count)
    {
        for (int n = MAXINV - count; n < MAXINV; n++) {
            Item it = thing(0, 0);

            npc->item[n] = (unsigned)it.nr();
            it->carried = (unsigned)npc.nr();
        }
    }
    int backpack_used()
    {
        int used = 0;

        for (int n = 0; n < MAXINV; n++) {
            used += npc->item[n] != 0;
        }
        return used;
    }
    bool in_backpack(Item it)
    {
        for (int n = 0; n < MAXINV; n++) {
            if (npc->item[n] == (unsigned)it.nr()) {
                return true;
            }
        }
        return false;
    }
};

} // namespace

TEST_CASE("grave looting: a looted two-handed weapon better than the sword also puts the torch away")
{
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);
    Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 2000);

    g.wear(g.npc, WN_RHAND, sword);
    g.wear(g.npc, WN_LHAND, torch);
    g.wear(g.body, WN_RHAND, twohander);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)twohander.nr());
    CHECK(g.npc->worn[WN_LHAND] == 0u);
    CHECK(g.in_backpack(sword));
    CHECK(g.in_backpack(torch));
    CHECK(g.npc.hand().empty());
    CHECK(g.body->worn[WN_RHAND] == 0u);
}

TEST_CASE("grave looting: a looted two-handed weapon no better than the sword is left in the grave")
{
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);
    Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 1000);

    g.wear(g.npc, WN_RHAND, sword);
    g.wear(g.npc, WN_LHAND, torch);
    g.wear(g.body, WN_RHAND, twohander);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)sword.nr());
    CHECK(g.npc->worn[WN_LHAND] == (unsigned)torch.nr());
    CHECK(g.body->worn[WN_RHAND] == (unsigned)twohander.nr());
}

TEST_CASE("grave looting: an empty right hand takes a looted two-handed weapon and puts the torch away")
{
    Grave g;
    Item torch = Grave::thing(PL_SHIELD, 1000);
    Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 10);

    g.wear(g.npc, WN_LHAND, torch);
    g.wear(g.body, WN_RHAND, twohander);
    g.npc->flags &= ~CF_UPDATE;
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)twohander.nr());
    CHECK(g.npc->worn[WN_LHAND] == 0u);
    CHECK(g.in_backpack(torch));
    CHECK(holds_well(g.npc));
    CHECK(g.npc.has(CF_UPDATE)); /* its values are worked out with the new weapon */
}

TEST_CASE("grave looting: a looted two-handed weapon needs backpack room for both hands' items")
{
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);
    Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 2000);

    g.wear(g.npc, WN_RHAND, sword);
    g.wear(g.npc, WN_LHAND, torch);
    g.fill_backpack(MAXINV - 1); /* one free slot: not enough */
    g.wear(g.body, WN_RHAND, twohander);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)sword.nr());
    CHECK(g.npc->worn[WN_LHAND] == (unsigned)torch.nr());
    CHECK(g.npc->item[0] == 0u);
    CHECK(g.body->worn[WN_RHAND] == (unsigned)twohander.nr());
}

TEST_CASE("grave looting: a looted torch stays in the grave under a two-handed weapon")
{
    Grave g;
    Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 2000), torch = Grave::thing(PL_SHIELD, 1000);

    g.wear(g.npc, WN_RHAND, twohander);
    g.wear(g.body, WN_LHAND, torch);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)twohander.nr());
    CHECK(g.npc->worn[WN_LHAND] == 0u);
    CHECK(g.body->worn[WN_LHAND] == (unsigned)torch.nr());
}

TEST_CASE("grave looting: a looted torch goes into a free left hand beside a one-handed sword")
{
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);

    g.wear(g.npc, WN_RHAND, sword);
    g.wear(g.body, WN_LHAND, torch);
    g.loot();
    CHECK(g.npc->worn[WN_LHAND] == (unsigned)torch.nr());
    CHECK(g.body->worn[WN_LHAND] == 0u);
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)sword.nr());
    CHECK(g.backpack_used() == 0);
}

TEST_CASE("grave looting: a looted better one-handed sword keeps the torch")
{
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);
    Item better = Grave::thing(PL_WEAPON, 2000);

    g.wear(g.npc, WN_RHAND, sword);
    g.wear(g.npc, WN_LHAND, torch);
    g.wear(g.body, WN_RHAND, better);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)better.nr());
    CHECK(g.npc->worn[WN_LHAND] == (unsigned)torch.nr());
    CHECK(g.in_backpack(sword));
    CHECK(g.backpack_used() == 1);
}

TEST_CASE("grave looting: a looted two-handed weapon with just enough backpack room")
{
    for (bool with_sword : {true, false}) {
        INFO("a sword in the right hand: ", with_sword);
        Grave g;
        Item sword = Grave::thing(PL_WEAPON, 1000), torch = Grave::thing(PL_SHIELD, 1000);
        Item twohander = Grave::thing(PL_WEAPON | PL_TWOHAND, 2000);

        if (with_sword) {
            g.wear(g.npc, WN_RHAND, sword);
        }
        g.wear(g.npc, WN_LHAND, torch);
        g.fill_backpack(MAXINV - (with_sword ? 2 : 1));
        g.wear(g.body, WN_RHAND, twohander);
        g.loot();
        CHECK(g.npc->worn[WN_RHAND] == (unsigned)twohander.nr());
        CHECK(g.npc->worn[WN_LHAND] == 0u);
        CHECK(g.in_backpack(torch));
        CHECK(g.in_backpack(sword) == with_sword);
        CHECK(g.backpack_used() == MAXINV);
    }
}

TEST_CASE("grave looting: a better looted item with the backpack full leaves the worn one worn and the hand empty")
{
    /* storing the worn item failed and left it in the hand as well as worn; the next item looted then threw
       the hand's item away, so the worn slot pointed at an empty item */
    Grave g;
    Item sword = Grave::thing(PL_WEAPON, 1000), better = Grave::thing(PL_WEAPON, 2000);
    Item ring = Grave::thing(PL_RING, 10);

    g.wear(g.npc, WN_RHAND, sword);
    g.fill_backpack(MAXINV);
    g.wear(g.body, WN_RHAND, better);
    g.wear(g.body, WN_RRING, ring);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == (unsigned)sword.nr());
    CHECK(sword->used == USE_ACTIVE);
    CHECK(g.npc.hand().empty());
    CHECK(g.body->worn[WN_RHAND] == (unsigned)better.nr());
    const bool ring_taken =
            g.npc->worn[WN_RRING] == (unsigned)ring.nr() || g.npc->worn[WN_LRING] == (unsigned)ring.nr();

    CHECK(ring_taken);
}

TEST_CASE("grave looting: only an evil NPC loots, and only while the gods allow it")
{
    Grave g;
    Item ring = Grave::thing(PL_RING, 10);

    g.wear(g.body, WN_RRING, ring);
    g.npc->alignment = 0;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
    g.npc->alignment = -1;
    globals()->flags &= ~GF_LOOTING;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
    globals()->flags |= GF_LOOTING;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == 0u);
}

TEST_CASE("grave looting: an NPC that is not looting yet looks for graves only on its own tick of sixteen")
{
    Grave g;
    Item ring = Grave::thing(PL_RING, 10);

    g.wear(g.body, WN_RRING, ring);
    g.npc->flags &= ~CF_ISLOOTING;
    globals()->ticker = (g.npc.nr() & 15) + 1;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
    globals()->ticker = 16 * 5 + (g.npc.nr() & 15);
    g.loot();
    CHECK(g.body->worn[WN_RRING] == 0u);
    CHECK(g.npc.has(CF_ISLOOTING));
}

TEST_CASE("grave looting: a ghost companion does not loot even with the flag")
{
    Grave g;
    Item ring = Grave::thing(PL_RING, 10);

    define_char_template(CT_COMPANION, {.name = "Ghost", .alignment = -50, .x = ARENA_X, .y = ARENA_Y});
    g.wear(g.body, WN_RRING, ring);
    g.npc->temp = CT_COMPANION;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
}

TEST_CASE("grave looting: not beside the grave, or not facing it, it walks to it first")
{
    Grave g;
    Item ring = Grave::thing(PL_RING, 10);

    g.wear(g.body, WN_RRING, ring);
    g.npc->dir = DX_UP; /* beside it but looking away */
    g.loot();
    CHECK(g.npc->misc_action == DR_USE);
    CHECK(g.npc->misc_target1 == ARENA_X + 1);
    CHECK(g.npc->misc_target2 == ARENA_Y);
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());

    g.npc->misc_action = DR_IDLE;
    game().map.remove(g.npc);
    REQUIRE(g.npc.place_at(ARENA_X - 3, ARENA_Y));
    g.npc->dir = DX_RIGHT;
    g.loot();
    CHECK(g.npc->misc_action == DR_USE);
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
}

TEST_CASE("grave looting: a grave with nothing left worth taking is remembered and not visited again, and the looting "
          "flag is dropped")
{
    Grave g;

    g.loot();
    CHECK_FALSE(g.npc.has(CF_ISLOOTING));
    CHECK(g.npc->npc_state.graves_seen[0] == g.grave.nr());

    /* a new thing in it is ignored: the grave was searched */
    Item ring = Grave::thing(PL_RING, 10);

    g.wear(g.body, WN_RRING, ring);
    g.npc->flags |= CF_ISLOOTING;
    g.loot();
    CHECK(g.body->worn[WN_RRING] == (unsigned)ring.nr());
}

TEST_CASE("grave looting: the graves it remembers are forty, the newest first, and the oldest is forgotten")
{
    Grave g;

    for (int k = 0; k < 40; k++) {
        g.npc->npc_state.graves_seen[k] = 1000 + k;
    }
    g.loot();
    CHECK(g.npc->npc_state.graves_seen[0] == g.grave.nr());
    CHECK(g.npc->npc_state.graves_seen[1] == 1000);
    CHECK(g.npc->npc_state.graves_seen[39] == 1038);
}

TEST_CASE("grave looting: it takes the gold of the dead when nothing else is left")
{
    Grave g;

    g.body->gold = 1250;
    g.npc->gold = 50;
    g.loot();
    CHECK(g.npc->gold == 1300);
    CHECK(g.body->gold == 0);
    CHECK(g.npc.has(CF_ISLOOTING));
}

TEST_CASE("grave looting: it takes a worn item before one in the backpack, and the backpack's items one at a time")
{
    Grave g;
    Item ring = Grave::thing(PL_RING, 100), second = Grave::thing(PL_RING, 50);

    g.wear(g.body, WN_RRING, ring);
    g.body->item[3] = (unsigned)second.nr();
    second->carried = (unsigned)g.body.nr();
    g.loot();
    CHECK(g.body->item[3] == (unsigned)second.nr()); /* one item a visit */
    const bool first = g.npc->worn[WN_RRING] == (unsigned)ring.nr() || g.npc->worn[WN_LRING] == (unsigned)ring.nr();

    CHECK(first);
    g.loot();
    const bool both = g.npc->worn[WN_RRING] && g.npc->worn[WN_LRING];

    CHECK(both);
    CHECK(g.body->item[3] == 0u);
}

TEST_CASE("grave looting: it does not put on what it lacks the strength, skill or points for")
{
    Grave g;
    Item heavy = Grave::thing(PL_WEAPON, 100);
    Item skilled = Grave::thing(PL_RING, 100);
    Item hp_item = Grave::thing(PL_NECK, 100);
    Item end_item = Grave::thing(PL_CLOAK, 100);
    Item mana_item = Grave::thing(PL_HEAD, 100);

    heavy->attrib[AT_STREN][IB_REQUIRED] = 120;
    skilled->skill[SK_SWORD][IB_REQUIRED] = 120;
    hp_item->hp[IB_REQUIRED] = 5000;
    end_item->end[IB_REQUIRED] = 5000;
    mana_item->mana[IB_REQUIRED] = 5000;
    g.wear(g.body, WN_RHAND, heavy);
    g.wear(g.body, WN_RRING, skilled);
    g.wear(g.body, WN_NECK, hp_item);
    g.wear(g.body, WN_CLOAK, end_item);
    g.wear(g.body, WN_HEAD, mana_item);
    g.loot();
    CHECK(g.npc->worn[WN_RHAND] == 0u);
    CHECK(g.npc->worn[WN_RRING] == 0u);
    CHECK(g.npc->worn[WN_NECK] == 0u);
    CHECK(g.npc->worn[WN_CLOAK] == 0u);
    CHECK(g.npc->worn[WN_HEAD] == 0u);
    CHECK(g.body->worn[WN_RHAND] == (unsigned)heavy.nr());
}

TEST_CASE("grave looting: an item is better by five for each attribute point it adds, a tenth of its value, fifty for "
          "a point of weapon or armor, less its damage")
{
    struct Row {
        const char *what;
        int worn_value;                           /* the ring it wears: this much value */
        int attrib, value, weapon, armor, damage; /* the ring in the grave */
        bool taken;
    };
    const Row rows[] = {
            {"equal: kept", 100, 2, 0, 0, 0, 0, false},
            {"one attribute point more", 100, 3, 0, 0, 0, 0, true},
            {"value ten times better", 100, 0, 1001, 0, 0, 0, true},
            {"value just as good", 100, 0, 100, 0, 0, 0, false},
            {"a point of weapon is fifty", 100, 0, 0, 1, 0, 0, true},
            {"a point of armor is fifty", 100, 0, 0, 0, 1, 0, true},
            {"damage takes from it", 1000, 0, 1000, 0, 0, 1, false},
            {"better by value by one, but one of damage", 100, 0, 110, 0, 0, 1, false},
    };

    for (const Row &r : rows) {
        Grave g;
        Item worn = Grave::thing(PL_RING, r.worn_value), cand = Grave::thing(PL_RING, r.value);
        Item full = Grave::thing(PL_RING, 100000);

        INFO(std::string(r.what));
        g.wear(g.npc, WN_RRING, worn);
        g.wear(g.npc, WN_LRING, full); /* both ring slots in use: the one worn is the one to beat */
        cand->attrib[AT_AGIL][IB_WORN] = (signed char)r.attrib;
        cand->weapon[0] = (unsigned char)r.weapon;
        cand->armor[0] = (unsigned char)r.armor;
        cand->damage_state = (unsigned char)r.damage;
        g.wear(g.body, WN_RRING, cand);
        g.loot();
        CHECK((g.npc->worn[WN_RRING] == (unsigned)cand.nr()) == r.taken);
    }
}

TEST_CASE("grave looting: it takes the essences of the greenlings and the ratlings into a free backpack slot, and "
          "nothing else of the backpack")
{
    Grave g;

    define_item_template(IT_GREENLINGESSENCE, {.name = "essence"});
    define_item_template(IT_RATLINGESSENCE, {.name = "essence"});
    Item green = Item::create(IT_GREENLINGESSENCE), rat = Item::create(IT_RATLINGESSENCE);
    Item junk = Grave::thing(0, 0);

    g.body->item[0] = (unsigned)junk.nr();
    g.body->item[1] = (unsigned)green.nr();
    g.body->item[2] = (unsigned)rat.nr();
    for (Item it : {junk, green, rat}) {
        it->carried = (unsigned)g.body.nr();
    }
    g.loot();
    CHECK(g.in_backpack(green));
    g.loot();
    CHECK(g.in_backpack(rat));
    CHECK(holds_well(g.npc));
    CHECK_FALSE(g.in_backpack(junk));
    CHECK(g.body->item[0] == (unsigned)junk.nr());
}

TEST_CASE("grave looting: with its backpack nearly full (slot 38 taken) it takes no more essences")
{
    Grave g;

    define_item_template(IT_GREENLINGESSENCE, {.name = "essence"});
    Item green = Item::create(IT_GREENLINGESSENCE);

    g.body->item[0] = (unsigned)green.nr();
    green->carried = (unsigned)g.body.nr();
    g.fill_backpack(2);
    g.loot();
    CHECK_FALSE(g.in_backpack(green));
}

TEST_CASE(
        "grave looting: what it holds in its hand goes into the backpack first, and is destroyed when there is no room")
{
    Grave g;
    Item held = Grave::thing(0, 0);
    Item ring = Grave::thing(PL_RING, 10);

    g.npc.hand().hold(held);
    held->carried = (unsigned)g.npc.nr();
    g.wear(g.body, WN_RRING, ring);
    g.loot();
    CHECK(g.in_backpack(held));
    CHECK(g.npc.hand().empty());

    Grave h;
    Item held2 = Grave::thing(0, 0), ring2 = Grave::thing(PL_RING, 10);

    h.fill_backpack(MAXINV);
    h.npc.hand().hold(held2);
    held2->carried = (unsigned)h.npc.nr();
    h.wear(h.body, WN_RRING, ring2);
    h.loot();
    CHECK(held2->used == USE_EMPTY);
    CHECK(h.npc.hand().empty());
}

/* ---- what an NPC does when it is hit, or sees others fight ---- */

namespace {

bool is_enemy(Character npc, Character other)
{
    const int idx = other.nr() | (other.identity() << 16);

    for (int n = 0; n < ENEMIES; n++) {
        if (npc->npc_state.enemies[n] == idx) {
            return true;
        }
    }
    return false;
}

int count_named(const char *name)
{
    int n = 0;

    for (Character c : Character::all()) {
        n += c->used == USE_ACTIVE && !strcmp(c->name, name);
    }
    return n;
}

} // namespace

TEST_CASE("got hit: it wakes for a minute and makes the attacker its enemy, who is also what it goes for")
{
    BlankWorld w;
    Character npc = caster({});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 2});

    npc->any.awake = 0;
    npc->any.group = 5; /* an NPC never fights its own group, and a player is in none */
    CHECK(npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 5));
    CHECK(npc->any.awake == minutes(1));
    CHECK(is_enemy(npc, foe));
    CHECK(npc->attack_cn == foe.nr());
    CHECK(npc->npc_state.job_priority == 2);
    CHECK(npc->npc_state.enemy_pos == (ARENA_Y)*MAPX + ARENA_X + 2);
}

TEST_CASE("got missed: a miss is an attack all the same")
{
    BlankWorld w;
    Character npc = caster({});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 2});

    npc->any.group = 5;
    CHECK(npc_brain(NSP_NONE).on_got_miss(npc.as_npc(), foe));
    CHECK(is_enemy(npc, foe));
}

TEST_CASE("got hit: an attacker of its own group is never an enemy")
{
    BlankWorld w;
    Character npc = caster({});
    Character mate = make_npc({.name = "Mate", .x = ARENA_X + 2});

    npc->any.group = 7;
    mate->any.group = 7;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), mate, 3);
    CHECK_FALSE(is_enemy(npc, mate));
    CHECK(npc->attack_cn == 0);
}

TEST_CASE("got hit: by someone it cannot see, it panics for thirty seconds and makes no enemy")
{
    BlankWorld w;
    Character npc = caster({});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 90});

    npc->a_hp = npc->hp[ST_TOTAL] * 1000;
    npc->any.group = 5;
    globals()->ticker = 3000;
    CHECK(npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 5));
    CHECK(npc->npc_state.invisible_attack == 3000 + seconds(30));
    CHECK_FALSE(is_enemy(npc, foe));
    CHECK(npc->attack_cn == 0);
}

TEST_CASE("got hit: a peaceful NPC attacked by a player calls a Peacekeeper that fights the attacker for two minutes")
{
    BlankWorld w;
    define_char_template(CT_PEACEKEEPER, {.name = "Peacekeeper", .x = 0, .y = 0});
    Character npc = caster({}, {.name = "Villager"});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});
    Listener ear(MAXPLAYER - 1);

    ear.attach(foe.nr());
    npc->flags |= CF_INNOCENT;
    globals()->ticker = 5000;
    /* what a Peacekeeper is made with: it goes for others and walks about */
    world.char_templates[CT_PEACEKEEPER].npc.fight_mode = 1;
    world.char_templates[CT_PEACEKEEPER].npc_state.frustration = 9;
    world.char_templates[CT_PEACEKEEPER].npc.attack_groups[0] = 5;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 5);
    CHECK(npc->npc_state.god_call_time == 5000 + minutes(1));
    CHECK(count_named("Shadow of Peace") == 1);
    CHECK(pictures(npc) == Ints{SPELL_VISUAL_SKUA_GRACE});

    Character keeper;

    for (Character c : Character::all()) {
        if (c->used == USE_ACTIVE && !strcmp(c->name, "Shadow of Peace")) {
            keeper = c;
        }
    }
    REQUIRE(keeper);
    CHECK(keeper->temp == CT_COMPANION);
    CHECK(keeper->any.group == npc.own_group());
    CHECK(keeper->npc.help_group == npc.own_group());
    CHECK(keeper->npc.fight_mode == 0);
    CHECK(keeper->npc.attack_groups[0] == 0);
    CHECK(keeper->npc_state.frustration == 0);
    CHECK(std::string(keeper->reference) == "Shadow of Peace");
    CHECK(std::string(keeper->description) == "You see a Shadow of Peace.");
    CHECK(pictures(keeper) == Ints{SPELL_VISUAL_SKUA_SUMMON});
    CHECK(keeper->npc_state.enemies[0] == (int)(foe.nr() | (foe.identity() << 16)));
    CHECK(keeper->npc_state.master == npc.nr());
    CHECK(keeper->npc.die_at == 5000 + minutes(2));
    CHECK(keeper->npc_state.god_call_time == 5000 + minutes(1));
    CHECK(abs(keeper->x - foe->x) <= 3);

    /* hit again in the same minute: no second one */
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 5);
    CHECK(count_named("Shadow of Peace") == 1);
    const std::vector<std::string> heard = told(ear);
    bool skua = false;

    for (const std::string &line : heard) {
        skua = skua || line.find("Protect the innocent") != std::string::npos;
    }
    CHECK(skua);
}

TEST_CASE("got hit: only a player's attack calls a Peacekeeper; one named Peacekeeper only when it is below half its "
          "health")
{
    BlankWorld w;
    define_char_template(CT_PEACEKEEPER, {.name = "Peacekeeper"});
    Character npc = caster({}, {.name = "Villager"});
    Character other = make_npc({.name = "Other", .x = ARENA_X + 3});

    npc->flags |= CF_INNOCENT;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), other, 5);
    CHECK(count_named("Shadow of Peace") == 0);

    Character keeper = caster({}, {.name = "Peacekeeper", .x = ARENA_X + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 12});

    keeper->flags |= CF_INNOCENT;
    keeper->a_hp = keeper->hp[ST_TOTAL] * 500;
    npc_brain(NSP_NONE).on_got_hit(keeper.as_npc(), foe, 5);
    CHECK(count_named("Shadow of Peace") == 0);
    keeper->a_hp = keeper->hp[ST_TOTAL] * 500 - 1;
    npc_brain(NSP_NONE).on_got_hit(keeper.as_npc(), foe, 5);
    CHECK(count_named("Shadow of Peace") == 1);
}

TEST_CASE("got hit: a good NPC low on mana asks Skua for it and gets its mana back, once in two minutes")
{
    BlankWorld w;
    Character npc = caster({}, {.name = "Priest", .mana = 100});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    npc->alignment = 1001;
    npc->a_mana = npc->mana[ST_TOTAL] * 333 - 1;
    globals()->ticker = 8000;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->a_mana == npc->mana[ST_TOTAL] * 1000);
    CHECK(npc->npc_state.god_call_time == 8000 + minutes(2));

    npc->a_mana = 1000;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->a_mana == 1000); /* asked a moment ago */
    globals()->ticker += minutes(2) + 1;
    npc->a_mana = npc->mana[ST_TOTAL] * 333; /* not below a third */
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->a_mana == npc->mana[ST_TOTAL] * 333);
}

TEST_CASE("got hit: a guard below two thirds of its health shouts for help once a minute")
{
    BlankWorld w;
    Character npc = caster({}, {.name = "Guard"});
    Character helper = caster({}, {.name = "Helper", .x = ARENA_X + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    npc->any.group = 5;
    npc->npc.shout_code = 5;
    npc->npc_state.shout_pos = 77; /* where it was going to help somebody itself */
    copy_text(npc->npc.say_guard_shout, "Help me against %s!");
    Listener ear(MAXPLAYER - 1);

    ear.attach(foe.nr());
    helper->npc.help_code = 5;
    globals()->ticker = 9000;
    npc->npc_state.shout_time = 0;
    npc->a_hp = npc->hp[ST_TOTAL] * 666; /* exactly two thirds: not below */
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->npc_state.shout_time == 0);
    npc->a_hp = npc->hp[ST_TOTAL] * 666 - 1;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->npc_state.shout_time == 9000);
    CHECK(npc->npc_state.shout_pos == 0);
    CHECK(has(all_told(ear), "Help me against Foe!"));
    CHECK(helper->npc_state.shout_time == 9000); /* the helper heard it */
    CHECK(helper->npc_state.shout_pos == (ARENA_Y)*MAPX + ARENA_X);

    globals()->ticker = 9000 + minutes(1); /* exactly a minute: not yet */
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->npc_state.shout_time == 9000);
    globals()->ticker++;
    npc_brain(NSP_NONE).on_got_hit(npc.as_npc(), foe, 1);
    CHECK(npc->npc_state.shout_time == globals()->ticker);
}

namespace {

/* a watcher, two fighters of its sight and the call */
struct Fight {
    BlankWorld w;
    Character watcher, attacker, victim;

    Fight()
    {
        watcher = caster({}, {.name = "Watcher"});
        attacker = make_npc({.name = "Attacker", .x = ARENA_X + 3});
        victim = make_npc({.name = "Victim", .x = ARENA_X + 5});
        watcher->any.group = 3; /* none of the others is in its group */
        attacker->any.group = 4;
        victim->any.group = 5;
        copy_text(watcher->npc.say_enemy, "Die, %s!");
    }
    /* what somebody who stands by hears of it */
    std::string heard_attack()
    {
        Listener ear(MAXPLAYER - 1);

        ear.attach(make_player({.name = "Bystander", .x = ARENA_X + 1, .y = ARENA_Y + 3}).nr());
        told(ear);
        see_attack();
        return all_told(ear);
    }
    int see_attack()
    {
        return npc_brain(NSP_NONE).on_see_hit(watcher.as_npc(), attacker, victim);
    }
};

} // namespace

TEST_CASE("seeing a fight: an NPC that cannot see one of them does nothing about it, but the fight has been dealt with")
{
    for (bool attacker_gone : {true, false}) {
        INFO("the attacker is the unseen one ", attacker_gone);
        Fight f;
        Character gone = attacker_gone ? f.attacker : f.victim;

        f.watcher->npc.fight_mode = 1;
        game().map.remove(gone);
        REQUIRE(gone.place_at(ARENA_X + 90, ARENA_Y));
        CHECK(f.see_attack());
        CHECK_FALSE(is_enemy(f.watcher, f.attacker));
        CHECK_FALSE(is_enemy(f.watcher, f.victim));
        CHECK(f.watcher->any.awake == minutes(1));
    }
}

TEST_CASE("seeing a fight: one that stops fights takes the side of the better, by alignment: against the aggressor "
          "when it is no worse")
{
    struct Row {
        int fight_mode, attacker_align, victim_align;
        bool attacker_enemy;
    };
    /* diff = (attacker - 50) - victim; a fight mode over zero goes against the one the difference says,
       under zero the other way */
    const Row rows[] = {
            {1, 0, 0, true},   /* diff -50: the attacker is the wrong one */
            {1, 50, 0, true},  /* diff 0: still */
            {1, 51, 0, false}, /* diff 1: the victim is the wrong one */
            {-1, 0, 0, false}, /* the mode turned round */
            {-1, 51, 0, true},
    };

    for (const Row &r : rows) {
        Fight f;

        INFO("mode ", r.fight_mode, " attacker ", r.attacker_align, " victim ", r.victim_align);
        f.watcher->npc.fight_mode = r.fight_mode;
        f.attacker->alignment = r.attacker_align;
        f.victim->alignment = r.victim_align;
        CHECK(f.see_attack());
        CHECK(is_enemy(f.watcher, f.attacker) == r.attacker_enemy);
        CHECK(is_enemy(f.watcher, f.victim) == !r.attacker_enemy);
        for (int &e : f.watcher->npc_state.enemies) {
            e = 0;
        }
        CHECK(has(f.heard_attack(), r.attacker_enemy ? "Die, Attacker!" : "Die, Victim!"));
    }
}

TEST_CASE("seeing a fight: one set to protect a template takes the side of its protege and tells itself to help him")
{
    Fight f;

    f.watcher->npc.protect_template = FIXTURE_CHAR_TEMPLATE;
    f.victim->temp = FIXTURE_CHAR_TEMPLATE;
    f.attacker->temp = 7;
    CHECK_FALSE(f.see_attack());
    CHECK(is_enemy(f.watcher, f.attacker));
    CHECK(f.watcher->npc_state.friend_hurt == f.victim.nr());
    for (int &e : f.watcher->npc_state.enemies) {
        e = 0;
    }
    CHECK(has(f.heard_attack(), "Die, Attacker!"));

    /* and the other way: the protege attacking */
    Fight g;

    g.watcher->npc.protect_template = FIXTURE_CHAR_TEMPLATE;
    g.attacker->temp = FIXTURE_CHAR_TEMPLATE;
    g.victim->temp = 7;
    g.see_attack();
    CHECK(is_enemy(g.watcher, g.victim));
    CHECK(g.watcher->npc_state.friend_hurt == g.attacker.nr());
}

TEST_CASE("seeing a fight: one with a master takes the master's side")
{
    Fight f;

    f.watcher->npc_state.master = (unsigned short)f.victim.nr();
    f.see_attack();
    CHECK(is_enemy(f.watcher, f.attacker));
    CHECK(f.watcher->npc_state.friend_hurt == f.victim.nr());

    Fight g;

    g.watcher->npc_state.master = (unsigned short)g.attacker.nr();
    g.see_attack();
    CHECK(is_enemy(g.watcher, g.victim));
    CHECK(g.watcher->npc_state.friend_hurt == g.attacker.nr());
}

TEST_CASE("seeing a fight: one that helps a group takes its side; a friend already being helped is kept")
{
    Fight f;

    f.watcher->npc.help_group = 5;
    f.see_attack();
    CHECK(is_enemy(f.watcher, f.attacker));
    CHECK(f.watcher->npc_state.friend_hurt == f.victim.nr());

    Fight g;

    g.watcher->npc.help_group = 4; /* the attacker's group is attacking */
    g.watcher->npc_state.friend_hurt = 77;
    g.see_attack();
    CHECK(is_enemy(g.watcher, g.victim));
    CHECK(g.watcher->npc_state.friend_hurt == 77);
}

TEST_CASE("seeing a fight: the ghost companions of the watcher are friends to help, whichever side they are on")
{
    Fight f;

    define_char_template(CT_COMPANION, {.name = "Ghost"});
    f.victim->temp = CT_COMPANION;
    f.victim->npc_state.master = (unsigned short)f.watcher.nr();
    f.see_attack();
    CHECK(f.watcher->npc_state.friend_hurt == f.victim.nr());

    f.victim->temp = 0;
    f.victim->npc_state.master = 0;
    f.watcher->npc_state.friend_hurt = 0;

    f.watcher->npc_state.friend_hurt = 0;
    f.attacker->temp = CT_COMPANION;
    f.attacker->npc_state.master = (unsigned short)f.watcher.nr();
    f.see_attack();
    CHECK(f.watcher->npc_state.friend_hurt == f.attacker.nr());
}

TEST_CASE("seeing a fight with no side to take: it goes on to look at both fighters")
{
    Fight f;

    f.watcher->npc.attack_groups[0] = 3;
    f.watcher->npc.attack_groups[1] = 99; /* attacks anyone not in its group or 99... */
    f.attacker->any.group = 50;
    f.victim->any.group = 3;
    f.see_attack();
    /* the attacker of another group becomes an enemy by on_see */
    CHECK(is_enemy(f.watcher, f.attacker));
}

TEST_CASE("kills: the NPC forgets a dead enemy, and its target, enemy place and panic; it says its kill text only for "
          "its own kill")
{
    BlankWorld w;
    Character npc = caster({});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 2});
    Character other = make_player({.name = "Other", .x = ARENA_X + 4});
    Listener ear(MAXPLAYER - 1);

    ear.attach(other.nr());
    copy_text(npc->npc.say_kill, "Gotcha, %s!");
    npc->any.group = 5;
    npc.as_npc().make_enemy(foe, 1);
    npc.as_npc().make_enemy(other, 1);
    npc->npc_state.invisible_attack = 99;
    REQUIRE(is_enemy(npc, foe));
    CHECK(npc_brain(NSP_NONE).on_did_kill(npc.as_npc(), foe));
    CHECK_FALSE(is_enemy(npc, foe));
    CHECK(is_enemy(npc, other));
    CHECK(npc->attack_cn != foe.nr());
    CHECK(npc->npc_state.enemy_pos == 0);
    CHECK(npc->npc_state.enemy_pos_time == 0);
    CHECK(npc->npc_state.invisible_attack == 0);
    CHECK(all_told(ear).find("Gotcha, Foe!") != std::string::npos);

    /* another's kill: forgotten, said nothing */
    CHECK(npc_brain(NSP_NONE).on_see_kill(npc.as_npc(), foe, other));
    CHECK_FALSE(is_enemy(npc, other));
    CHECK(all_told(ear).find("Gotcha, Other!") == std::string::npos);

    /* nobody it knew */
    CHECK_FALSE(npc_brain(NSP_NONE).on_did_kill(npc.as_npc(), foe));
}

TEST_CASE("shouts: an NPC with the same help code runs to the call, forgetting what it was doing")
{
    BlankWorld w;
    Character npc = caster({});
    Character caller = make_npc({.name = "Caller", .x = ARENA_X + 6});

    npc->npc.help_code = 9;
    npc.walk_to(4, ARENA_Y);
    npc->misc_action = DR_USE;
    copy_text(npc->npc.say_rescue, "I am coming, %s!");
    Listener ear(MAXPLAYER - 1);

    ear.attach(make_player({.name = "Bystander", .x = ARENA_X + 2}).nr());
    told(ear);
    globals()->ticker = 777;
    CHECK(npc_brain(NSP_NONE).on_shout(npc.as_npc(), caller, 9, ARENA_X + 6, ARENA_Y + 1));
    CHECK(has(all_told(ear), "I am coming, Caller!"));
    CHECK(npc->npc_state.shout_pos == (ARENA_Y + 1) * MAPX + ARENA_X + 6);
    CHECK(npc->npc_state.shout_time == 777);
    CHECK_FALSE(npc.is_walking());
    CHECK(npc->misc_action == 0);
    CHECK(npc->any.awake == minutes(1));

    npc->npc_state.shout_time = 0;
    CHECK_FALSE(npc_brain(NSP_NONE).on_shout(npc.as_npc(), caller, 8, 1, 1));
    CHECK(npc->npc_state.shout_time == 0);
    npc->npc.help_code = 0;
    CHECK_FALSE(npc_brain(NSP_NONE).on_shout(npc.as_npc(), caller, 0, 1, 1));
}

TEST_CASE("death: an NPC with something to say when killed says it by chance, only when someone killed it")
{
    BlankWorld w;
    Character npc = caster({});
    Character killer = make_player({.name = "Killer", .x = ARENA_X + 2});
    Listener ear(MAXPLAYER - 1);

    ear.attach(killer.nr());
    copy_text(npc->npc.say_death, "Argh, %s!");
    npc->npc.death_talk = 100;
    CHECK(npc_brain(NSP_NONE).on_died(npc.as_npc(), killer));
    CHECK(all_told(ear).find("Argh, Killer!") != std::string::npos);
    npc->npc.death_talk = 0;
    CHECK_FALSE(npc_brain(NSP_NONE).on_died(npc.as_npc(), killer));
    npc->npc.death_talk = 100;
    CHECK_FALSE(npc_brain(NSP_NONE).on_died(npc.as_npc(), Character()));
}

TEST_CASE("stepping on a trap: an NPC of the flame or Shiva kind takes the one who hit it for an enemy; others do not "
          "care")
{
    for (int sub : {(int)NSS_FLAME, (int)NSS_SHIVA, 0}) {
        BlankWorld w;
        Character npc = caster({});
        Character other = make_player({.name = "Other", .x = ARENA_X + 2});

        INFO("sub driver ", sub);
        npc->any.group = 5;
        npc->npc.special_sub = sub;
        const int r = npc_brain(NSP_NONE).on_hit_me(npc.as_npc(), other);

        CHECK(r == (sub != 0 ? 1 : 0));
        CHECK(is_enemy(npc, other) == (sub != 0));
    }

    BlankWorld w;
    Character npc = caster({});
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    npc->npc.special_sub = NSS_FLAME;
    CHECK(npc_brain(NSP_NONE).on_hit_me(npc.as_npc(), far)); /* unseen: dealt with, nothing done */
    CHECK_FALSE(is_enemy(npc, far));
}

namespace {

/* a watcher and a player it sees, within the sound of each other */
struct Meeting {
    BlankWorld w;
    Character npc, pl;
    Listener ear{MAXPLAYER - 1};

    Meeting()
    {
        npc = caster({}, {.name = "Greeter"});
        pl = make_player({.name = "Visitor", .x = ARENA_X + 2});
        ear.attach(pl.nr());
        npc->any.group = 5;
        npc->npc_state.talked_to[0] =
                1; /* a greeter has to have met somebody ("hope we never have a character nr 1") */
        globals()->ticker = 10000;
    }
    int see()
    {
        return npc_brain(NSP_NONE).on_see(npc.as_npc(), pl);
    }
};

} // namespace

TEST_CASE("seeing someone: a player seen wakes the NPC for a minute; one it cannot see is processed and ignored")
{
    Meeting m;

    m.npc->any.awake = 0;
    CHECK(m.see() == 0);
    CHECK(m.npc->any.awake == minutes(1));

    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    CHECK(npc_brain(NSP_NONE).on_see(m.npc.as_npc(), far) == 1);
    CHECK_FALSE(is_enemy(m.npc, far));
}

TEST_CASE("seeing someone: a ghost companion is glad to see its master and its waiting time begins again")
{
    Meeting m;

    define_char_template(CT_COMPANION, {.name = "Ghost"});
    m.npc->temp = CT_COMPANION;
    m.npc->npc_state.master = (unsigned short)m.pl.nr();
    m.npc->npc_state.no_see_master_time = 5;
    m.see();
    CHECK(m.npc->npc_state.no_see_master_time == globals()->ticker + COMPANION_TIMEOUT);
}

TEST_CASE("seeing someone: an enemy it has noted is attacked at once, unless it is fighting already")
{
    {
        Meeting m;

        m.npc.as_npc().make_enemy(m.pl, 1);
        m.npc->attack_cn = 0;
        m.npc.walk_to(9, ARENA_Y);
        m.npc->npc_state.job_priority = 0;
        CHECK(m.see() == 1);
        CHECK(m.npc->attack_cn == m.pl.nr());
        CHECK_FALSE(m.npc.is_walking());
        CHECK(m.npc->npc_state.job_priority == 2);
    }
    Meeting n;
    Character busy = make_npc({.name = "Busy", .x = ARENA_X + 6});

    n.npc.as_npc().make_enemy(n.pl, 1);
    n.npc->attack_cn = (unsigned short)busy.nr();
    n.see();
    CHECK(n.npc->attack_cn == busy.nr());
}

TEST_CASE("seeing someone: one who is in none of the groups it attacks is made an enemy, with a word about it")
{
    Meeting m;

    copy_text(m.npc->npc.say_enemy, "Die, %s!");
    m.npc->npc.attack_groups[0] = 99;
    m.npc->npc.attack_groups[1] = 98;
    CHECK(m.see() == 1);
    CHECK(is_enemy(m.npc, m.pl));
    CHECK(all_told(m.ear).find("Die, Visitor!") != std::string::npos);
}

TEST_CASE("seeing someone: one in a group it attacks is left alone")
{
    Meeting m;

    m.pl->any.group = 98;
    m.npc->npc.attack_groups[0] = 99;
    m.npc->npc.attack_groups[1] = 98;
    CHECK(m.see() == 0);
    CHECK_FALSE(is_enemy(m.npc, m.pl));
}

TEST_CASE("seeing someone: the group number 65536 stands for every player and ghost companion")
{
    {
        Meeting m;

        m.npc->npc.attack_groups[0] = 65536;
        CHECK(m.see() == 0);
        CHECK_FALSE(is_enemy(m.npc, m.pl));
    }
    Meeting n;
    Character other = make_npc({.name = "Other", .x = ARENA_X + 5});

    n.npc->npc.attack_groups[0] = 65536;
    CHECK(npc_brain(NSP_NONE).on_see(n.npc.as_npc(), other) == 1); /* an NPC of another group is not exempt */
    CHECK(is_enemy(n.npc, other));
}

TEST_CASE("seeing someone: a guard with an attack distance ignores the one beyond it, measured from its resting place")
{
    {
        Meeting m;

        m.npc->npc.attack_groups[0] = 99;
        m.npc->npc.keyword = 2;
        m.npc->npc.attack_distance = 3;
        m.npc->npc.rest_pos = ARENA_Y * MAPX + ARENA_X - 1;
        CHECK(m.see() == 1); /* three away from the post: in range */
        CHECK(is_enemy(m.npc, m.pl));
    }
    Meeting n;

    n.npc->npc.attack_groups[0] = 99;
    n.npc->npc.keyword = 2;
    n.npc->npc.attack_distance = 2;
    n.npc->npc.rest_pos = ARENA_Y * MAPX + ARENA_X - 1;
    CHECK(n.see() == 0);
    CHECK_FALSE(is_enemy(n.npc, n.pl));
}

TEST_CASE("seeing someone: a guard that warns: inside the distance it attacks, up to twice the distance it warns every "
          "fifteen seconds")
{
    Meeting m;

    copy_text(m.npc->npc.say_warning, "Halt!");
    m.npc->npc.keyword = 1;
    m.npc->npc.attack_distance = 3;
    m.npc->npc.rest_pos = ARENA_Y * MAPX + ARENA_X + 2 - 5;
    m.npc->npc_state.stop_time = 0;
    /* the player is five from the post: more than three, less than six: a warning */
    CHECK(m.see() == 1);
    CHECK(all_told(m.ear).find("Halt!") != std::string::npos);
    CHECK(m.npc->npc_state.warn_time == globals()->ticker);

    /* again at once: nothing said */
    CHECK(m.see() == 0);
    CHECK(all_told(m.ear).find("Halt!") == std::string::npos);
    globals()->ticker += seconds(15) + 1;
    CHECK(m.see() == 1);

    /* close to the post: attacked */
    m.pl->x = 0;
    game().map.remove(m.pl);
    REQUIRE(m.pl.place_at(ARENA_X + 1, ARENA_Y));
    m.npc->npc.rest_pos = ARENA_Y * MAPX + ARENA_X;
    CHECK(m.see() == 1);
    CHECK(is_enemy(m.npc, m.pl));
}

TEST_CASE("seeing someone: the warning is only for a player who has not just said the password, and far ones are not "
          "bothered")
{
    Meeting m;

    m.npc->npc.keyword = 1;
    m.npc->npc.attack_distance = 3;
    m.npc->npc.rest_pos = ARENA_Y * MAPX + ARENA_X + 2;
    m.npc->npc_state.stop_time = globals()->ticker - minutes(2); /* exactly two minutes ago: still counts */
    CHECK(m.see() == 0);
    CHECK_FALSE(is_enemy(m.npc, m.pl));
    m.npc->npc_state.stop_time--;
    CHECK(m.see() == 1);
    CHECK(is_enemy(m.npc, m.pl));
}

TEST_CASE("seeing someone: a greeter says its greeting to a player it has not talked to, remembers the last four and "
          "waits thirty seconds")
{
    Meeting m;

    copy_text(m.npc->npc.say_greeting, "Hello, %s.");
    CHECK(m.see() == 0);
    CHECK(all_told(m.ear).find("Hello, Visitor.") != std::string::npos);
    CHECK(m.npc->npc_state.talked_to[0] == m.pl.nr());
    CHECK(m.npc->npc_state.talked_to[1] == 1);
    CHECK(m.npc->npc_state.greet_time2 == globals()->ticker + seconds(30));

    /* not twice */
    globals()->ticker += seconds(31);
    m.see();
    CHECK(all_told(m.ear).find("Hello") == std::string::npos);
}

TEST_CASE("seeing someone: no greeting for one it fights, to a character that is not a player, or across a wall of "
          "roofs, or before the time")
{
    {
        Meeting m;

        copy_text(m.npc->npc.say_greeting, "Hello.");
        m.npc->attack_cn = (unsigned short)m.pl.nr();
        m.see();
        CHECK(all_told(m.ear).find("Hello") == std::string::npos);
    }
    {
        Meeting m;

        copy_text(m.npc->npc.say_greeting, "Hello.");
        Tile::at(ARENA_X + 2, ARENA_Y)->flags |= MF_INDOORS;
        game().map.add_light(ARENA_X + 2, ARENA_Y, 100);
        m.see();
        CHECK(all_told(m.ear).find("Hello") == std::string::npos);
    }
    {
        Meeting m;

        copy_text(m.npc->npc.say_greeting, "Hello.");
        m.npc->npc_state.greet_time2 = globals()->ticker; /* not before: it is not yet later */
        m.see();
        CHECK(all_told(m.ear).find("Hello") == std::string::npos);
    }
    {
        Meeting m;

        copy_text(m.npc->npc.say_greeting, "Hello.");
        m.npc->npc_state.talked_to[0] = 0; /* it has never met anyone: legacy, it does not greet */
        m.see();
        CHECK(all_told(m.ear).find("Hello") == std::string::npos);
    }
}

TEST_CASE("seeing someone: the priest greets a purple player by a name of its own and anyone else as usual")
{
    {
        Meeting m;

        define_char_template(CT_PRIEST, {.name = "Priest"});
        m.npc->temp = CT_PRIEST;
        copy_text(m.npc->npc.say_greeting, "Welcome, %s.");
        m.pl->kindred |= KIN_PURPLE;
        m.see();
        CHECK(all_told(m.ear).find("Greetings, Visitor!") != std::string::npos);
    }
    Meeting n;

    define_char_template(CT_PRIEST, {.name = "Priest"});
    n.npc->temp = CT_PRIEST;
    copy_text(n.npc->npc.say_greeting, "Welcome, %s.");
    n.see();
    CHECK(all_told(n.ear).find("Welcome, Visitor.") != std::string::npos);
}

TEST_CASE("seeing someone: the keeper of the swords says what it thinks of the number of unique items the visitor "
          "carries")
{
    struct Row {
        int uniques;
        const char *words;
    };
    const Row rows[] = {{0, ""}, {1, "a sword dedicated to the gods"}, {2, "several swords dedicated to the gods"}};

    for (const Row &r : rows) {
        Meeting m;

        INFO(r.uniques, " unique items");
        m.npc->npc.special_sub = NSS_UNIQUEWARN;
        for (int u = 0; u < r.uniques; u++) {
            define_rare_weapon(280 + u);
            carry_item(m.pl, Carried::pack, u)->temp = (decltype(Item(1)->temp))(280 + u);
        }
        m.see();
        const std::string said = all_told(m.ear);

        if (r.uniques) {
            CHECK(said.find(r.words) != std::string::npos);
        } else {
            CHECK(said.find("sword") == std::string::npos);
        }
    }
}

namespace {

/* whether the character carries the item in his backpack or hand */
bool carries(Character c, Item it)
{
    for (auto [slot, i] : c.inventory()) {
        if (i.nr() == it.nr()) {
            return true;
        }
    }
    return c.hand().holds(it);
}

/* how many things of this template he has in his backpack */
int count_of(Character c, int temp)
{
    int n = 0;

    for (auto [slot, it] : c.inventory()) {
        n += it->temp == temp && it->used == USE_ACTIVE;
    }
    return n;
}

/* an NPC, a player who gives, and an item that the NPC wants (template FIXTURE_ITEM_TEMPLATE) */
struct Gift {
    BlankWorld w;
    Character npc, pl;
    Item item;
    Listener ear{MAXPLAYER - 1};

    Gift()
    {
        npc = caster({}, {.name = "Taker"});
        pl = make_player({.name = "Giver", .x = ARENA_X + 2});
        ear.attach(pl.nr());
        define_item_template(FIXTURE_ITEM_TEMPLATE, {.name = "token"});
        npc->npc.want_item = FIXTURE_ITEM_TEMPLATE;
        item = Item::create(FIXTURE_ITEM_TEMPLATE);
        REQUIRE(item);
        npc.hand().hold(item); /* what the NPC was just given sits in its hand */
        item->carried = (unsigned)npc.nr();
    }
    int give(int money = 0)
    {
        return npc_brain(NSP_NONE).on_give(npc.as_npc(), pl, item ? item.nr() : 0, money);
    }
};

} // namespace

TEST_CASE("given an item: from a player it wakes the NPC; from a sleeping NPC it is not even looked at")
{
    {
        Gift g;

        g.npc->any.awake = 0;
        g.give();
        CHECK(g.npc->any.awake == minutes(1));
    }
    Gift h;
    Character sleeper = make_npc({.name = "Sleeper", .x = ARENA_X + 5});

    h.npc->any.awake = 0;
    CHECK(npc_brain(NSP_NONE).on_give(h.npc.as_npc(), sleeper, h.item.nr(), 0) == 0);
    CHECK(h.item->used == USE_ACTIVE);
}

TEST_CASE("given an item: the NPC thanks the giver for the item it wanted")
{
    Gift g;

    g.give();
    CHECK(all_told(g.ear).find("Thank you Giver. That's the token I wanted.") != std::string::npos);
}

TEST_CASE("given an item: a trader of one thing for another gives its return gift, destroying what it was given")
{
    Gift g;

    define_item_template(500, {.name = "reward"});
    g.npc->npc.give_item = 500;
    g.give();
    CHECK(g.item->used == USE_EMPTY);
    CHECK(count_of(g.pl, 500) == 1);
    CHECK(all_told(g.ear).find("Here is your reward in exchange.") != std::string::npos);
}

TEST_CASE("given an item: a riddler uses it up and asks, whether he gives something for it or not")
{
    for (const int gift : {0, 500}) {
        CAPTURE(gift);
        Gift g;

        define_item_template(500, {.name = "reward"});
        game().knowledge = a_little_knowledge();
        g.npc->npc.know_area = RIDDLER_FIRST;
        g.npc->npc.give_item = gift;
        g.give();
        CHECK(g.npc.hand().empty());
        CHECK_FALSE(carries(g.pl, g.item));
        CHECK(game().riddles.guesser(g.npc) == g.pl);
        CHECK(count_of(g.pl, 500) == (gift ? 1 : 0));
    }
}

TEST_CASE("given an item: a riddler who is asking somebody else hands it back, and gives nothing for it")
{
    Gift g;
    const Character other = make_player({.name = "Other", .x = ARENA_X + 3});

    define_item_template(500, {.name = "reward"});
    game().knowledge = a_little_knowledge();
    g.npc->npc.know_area = RIDDLER_FIRST;
    g.npc->npc.give_item = 500;
    game().riddles.pose(g.npc, other);
    g.give();
    CHECK(all_told(g.ear).find("I'm still riddling Other") != std::string::npos);
    CHECK(g.npc.hand().empty());
    CHECK(g.item->used == USE_ACTIVE);
    CHECK(carries(g.pl, g.item));
    CHECK(count_of(g.pl, 500) == 0);
    CHECK(game().riddles.guesser(g.npc) == other);
}

TEST_CASE("given an item: something not wanted is handed back, with a word")
{
    Gift g;

    g.npc->npc.want_item = FIXTURE_ITEM_TEMPLATE - 1;
    g.give();
    CHECK(g.item->used == USE_ACTIVE);
    CHECK(g.npc.hand().empty());
    CHECK(carries(g.pl, g.item));
    CHECK(all_told(g.ear).find("Taker did not accept the token.") != std::string::npos);
}

TEST_CASE("given an item: a giver with a full backpack gets it back, or its reward, into the hand")
{
    for (bool wanted : {false, true}) {
        CAPTURE(wanted);
        Gift g;

        define_item_template(500, {.name = "reward"});
        g.npc->npc.want_item = wanted ? FIXTURE_ITEM_TEMPLATE : FIXTURE_ITEM_TEMPLATE - 1;
        g.npc->npc.give_item = 500;
        for (int n = 0; n < MAXINV; n++) {
            carry_item(g.pl, Carried::pack, n);
        }
        g.give();
        const Item held = g.pl.hand().item();

        REQUIRE(held);
        CHECK(held->temp == (wanted ? 500 : FIXTURE_ITEM_TEMPLATE));
        CHECK(held->used == USE_ACTIVE);
        CHECK(held->carried == g.pl.nr());
    }
}

TEST_CASE("given an item: what comes back into the giver's hand is not given again, nor what he gets for it")
{
    for (bool wanted : {false, true}) {
        INFO("wanted ", wanted);
        BlankWorld w;
        Listener ear(MAXPLAYER - 1);
        const Character pl = make_player({.name = "Ann", .skill = 40});
        const Character npc = make_npc({.name = "Jamil", .x = ARENA_X + 1});

        for (int x = ARENA_X - 1; x <= ARENA_X + 2; x++) { /* light enough to see him */
            Tile::at(x, ARENA_Y)->light = 200;
        }
        define_item_template(500, {.name = "reward"});
        for (int n = 0; n < MAXINV; n++) {
            carry_item(pl, Carried::pack, n);
        }
        const Item stick = carry_item(pl, Carried::hand, 0, {.name = "stick"});

        npc->npc.want_item = wanted ? stick->temp : 0;
        npc->npc.give_item = 500;
        ear.attach(pl.nr());
        pl->misc_action = DR_GIVE;
        pl->misc_target1 = (unsigned short)npc.nr();
        tick(TICKS * 5);
        const std::string heard = all_told(ear);
        const size_t first = heard.find("You give stick to Jamil.");

        REQUIRE(first != std::string::npos);
        CHECK(heard.find("You give", first + 1) == std::string::npos);
        CHECK(pl->misc_action == DR_IDLE);
        REQUIRE(pl.hand().item());
        CHECK(pl.hand().item()->temp == (wanted ? 500 : FIXTURE_ITEM_TEMPLATE));
    }
}

TEST_CASE("receiving an item: with the backpack and the hand full it lies on the ground beside, and it is told")
{
    Gift g;

    for (int n = 0; n < MAXINV; n++) {
        carry_item(g.pl, Carried::pack, n);
    }
    carry_item(g.pl, Carried::hand);
    const Item extra = make_item({.name = "extra", .x = ARENA_X + 9, .y = ARENA_Y + 9});

    Tile::at(extra->x, extra->y)->it = 0;
    CHECK(g.pl.receive(extra));
    CHECK(extra->carried == 0);
    CHECK(Tile::at(extra->x, extra->y)->it == (unsigned)extra.nr());
    CHECK(abs(extra->x - g.pl->x) <= 1);
    CHECK(abs(extra->y - g.pl->y) <= 1);
    CHECK(has(all_told(g.ear), "lies beside you"));
    CHECK(!g.pl.receive(Item()));
}

TEST_CASE("given money: the NPC does not take it and gives it back")
{
    Gift g;

    g.npc.hand().clear();
    g.item->used = USE_EMPTY;
    g.item = Item();
    g.npc->gold = 700;
    g.pl->gold = 0;
    g.give(300);
    CHECK(all_told(g.ear).find("I don't take money from you!") != std::string::npos);
    CHECK(g.pl->gold == 300);
    CHECK(g.npc->gold == 400);
}

/* ---- Grolmy, the stun-and-run brain ---- */

namespace {

/* Grolmy: she knows the spells a mage does, in a field of her own where nobody stands about */
Character grolmy(std::initializer_list<int> known = {}, const CharSpec &spec = {})
{
    Character c = caster(known, spec);

    c->npc.special = NSP_STUNRUN;
    c->any.group = 9;
    c->dir = DX_DOWN;
    return c;
}

int stunrun_high(Character c)
{
    return npc_brain(NSP_STUNRUN).high(c.as_npc());
}

} // namespace

TEST_CASE("Grolmy: it remembers whom it saw, each for two seconds, and the first free place of twenty")
{
    BlankWorld w;
    Character g = grolmy();
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 3});

    globals()->ticker = 400;
    CHECK(npc_brain(NSP_STUNRUN).on_see(g.as_npc(), a));
    CHECK(StunrunData(g).seen(0) == a.nr());
    CHECK(g->npc_state.stunrun.seen_time[0] == 400);
    globals()->ticker = 450;
    npc_brain(NSP_STUNRUN).on_see(g.as_npc(), b);
    CHECK(StunrunData(g).seen(1) == b.nr());
    globals()->ticker = 480;
    npc_brain(NSP_STUNRUN).on_see(g.as_npc(), a); /* the same one again: only the time moves */
    CHECK(StunrunData(g).seen(0) == a.nr());
    CHECK(StunrunData(g).seen(2) == 0);
    CHECK(g->npc_state.stunrun.seen_time[0] == 480);

    /* one it cannot see is not noted but the message is dealt with */
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    CHECK(npc_brain(NSP_STUNRUN).on_see(g.as_npc(), far));
    for (int n = 0; n < 20; n++) {
        CHECK(StunrunData(g).seen(n) != far.nr());
    }
}

TEST_CASE("Grolmy: with twenty in memory the next one is forgotten")
{
    BlankWorld w;
    Character g = grolmy();

    for (int n = 0; n < 20; n++) {
        StunrunData(g).set_seen(n, 100 + n);
    }
    Character late = make_player({.name = "Late", .x = ARENA_X + 2});

    npc_brain(NSP_STUNRUN).on_see(g.as_npc(), late);
    for (int n = 0; n < 20; n++) {
        CHECK(StunrunData(g).seen(n) == 100 + n);
    }
}

TEST_CASE("Grolmy: hit or missed, she notes the attacker as seen and as the one who attacked her")
{
    BlankWorld w;
    Character g = grolmy();
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 3});

    CHECK(npc_brain(NSP_STUNRUN).on_got_hit(g.as_npc(), a, 4));
    CHECK(StunrunData(g).attacker() == a.nr());
    CHECK(StunrunData(g).seen(0) == a.nr());
    CHECK(npc_brain(NSP_STUNRUN).on_got_miss(g.as_npc(), b));
    CHECK(StunrunData(g).attacker() == b.nr());
}

TEST_CASE("Grolmy: a fight she sees puts both fighters in the seen and the hurt memory, those she can see")
{
    BlankWorld w;
    Character g = grolmy();
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 3});
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    CHECK(npc_brain(NSP_STUNRUN).on_see_hit(g.as_npc(), a, b));
    const bool seen_both = (StunrunData(g).seen(0) == a.nr() && StunrunData(g).seen(1) == b.nr()) ||
                           (StunrunData(g).seen(0) == b.nr() && StunrunData(g).seen(1) == a.nr());
    const bool hurt_both = (StunrunData(g).hurt(0) == a.nr() && StunrunData(g).hurt(1) == b.nr()) ||
                           (StunrunData(g).hurt(0) == b.nr() && StunrunData(g).hurt(1) == a.nr());

    CHECK(seen_both);
    CHECK(hurt_both);
    CHECK(npc_brain(NSP_STUNRUN).on_see_miss(g.as_npc(), far, a)); /* the one she cannot see is skipped */
    CHECK(StunrunData(g).seen(2) == 0);
    CHECK(StunrunData(g).hurt(2) == 0);
}

TEST_CASE("Grolmy: tiles she may step to are in the map, not blocked, not for monsters, empty, and doors do not block")
{
    BlankWorld w;
    Character other = make_player({.name = "Other", .x = ARENA_X + 6});
    Item wall = make_item({.name = "wall", .flags = IF_MOVEBLOCK, .x = ARENA_X + 7, .y = ARENA_Y});
    Item door = make_item({.name = "door", .flags = IF_MOVEBLOCK, .driver = IDR_DOOR, .x = ARENA_X + 8, .y = ARENA_Y});

    CHECK(npc_check_target(ARENA_X, ARENA_Y));
    CHECK_FALSE(npc_check_target(0, ARENA_Y));
    CHECK_FALSE(npc_check_target(MAPX, ARENA_Y));
    CHECK_FALSE(npc_check_target(ARENA_X, 0));
    CHECK_FALSE(npc_check_target(ARENA_X, MAPY));
    CHECK(npc_check_target(1, 1));
    CHECK(npc_check_target(MAPX - 1, MAPY - 1));
    CHECK_FALSE(npc_check_target(ARENA_X + 6, ARENA_Y)); /* someone there */
    CHECK_FALSE(npc_check_target(ARENA_X + 7, ARENA_Y)); /* a wall */
    CHECK(npc_check_target(ARENA_X + 8, ARENA_Y));       /* a door: it opens */
    Tile::at(ARENA_X + 1, ARENA_Y)->flags |= MF_MOVEBLOCK;
    CHECK_FALSE(npc_check_target(ARENA_X + 1, ARENA_Y));
    Tile::at(ARENA_X + 2, ARENA_Y)->flags |= MF_NOMONST;
    CHECK_FALSE(npc_check_target(ARENA_X + 2, ARENA_Y));
    Tile::at(ARENA_X + 3, ARENA_Y)->to_ch = 5; /* about to be stepped on */
    CHECK_FALSE(npc_check_target(ARENA_X + 3, ARENA_Y));
    REQUIRE(wall);
    REQUIRE(door);
    REQUIRE(other);
}

TEST_CASE("Grolmy: all she does is decided in her high driver; the low one adds nothing")
{
    BlankWorld w;
    Character g = make_npc({.name = "Grolmy", .special = NSP_STUNRUN});

    g->npc.random_walk = 3; /* what any other NPC would do with this */
    npc_brain(NSP_STUNRUN).low(g.as_npc());
    CHECK_FALSE(g.is_walking());
    CHECK(g->misc_action == 0);
}

TEST_CASE("Grolmy: every turn she is awake and her old orders are cleared")
{
    BlankWorld w;
    Character g = grolmy();

    g->use_nr = 3;
    g->skill_nr = 4;
    g->attack_cn = 5;
    g.walk_to(6, 7);
    g->misc_action = 8;
    g->cerrno = 9;
    g->any.awake = 0;
    StunrunData(g).set_hometime(globals()->ticker + 10);
    stunrun_high(g);
    CHECK(g->any.awake == minutes(1));
    CHECK(g->use_nr == 0);
    CHECK(g->skill_nr == 0);
    CHECK(g->attack_cn == 0);
    CHECK_FALSE(g.is_walking());
    CHECK(g->misc_action == 0);
    CHECK(g->cerrno == 0);
}

TEST_CASE("Grolmy: tired she walks, rested she runs; fleeing she runs faster still")
{
    BlankWorld w;
    Character g = grolmy();

    g->a_end = 15000; /* exactly: not above */
    stunrun_high(g);
    CHECK(g->mode == 0);
    g->a_end = 15001;
    stunrun_high(g);
    CHECK(g->mode == 1);
}

TEST_CASE("Grolmy: hurt below two thirds she heals herself when she can")
{
    BlankWorld w;
    Character g = grolmy({SK_HEAL});

    g->a_hp = g->hp[ST_TOTAL] * 666;
    stunrun_high(g);
    CHECK(cast(g).skill == 0);
    g->a_hp = g->hp[ST_TOTAL] * 666 - 1;
    stunrun_high(g);
    CHECK(cast(g).skill == SK_HEAL);
    CHECK(cast(g).target == g.nr());
}

TEST_CASE("Grolmy: she puts her own spells on herself, the bless first, then the magic shield, protect and enhance")
{
    BlankWorld w;
    Character g = grolmy({SK_BLESS, SK_MSHIELD, SK_PROTECT, SK_ENHANCE}, {.mana = 200});
    const int order[] = {SK_BLESS, SK_MSHIELD, SK_PROTECT, SK_ENHANCE};

    for (int sk : order) {
        g->a_mana = 190000;
        g->any.queued_spells = 0;
        g->skill_nr = 0;
        stunrun_high(g);
        INFO("expected ", sk);
        CHECK(cast(g).skill == sk);
        g->skill[sk][ST_BARE] = 0;
    }
}

TEST_CASE("Grolmy: she runs from enemies near her, away from them, in the direction she faces on a tie")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 12, .y = ARENA_Y + 10});

    StunrunData(g).set_seen(0, foe.nr());
    g->npc_state.stunrun.seen_time[0] = globals()->ticker;
    g->dir = DX_LEFT; /* facing away from the foe on her right */
    stunrun_high(g);
    CHECK(g->goto_x == ARENA_X + 9);
    CHECK(g->goto_y == ARENA_Y + 10);
    CHECK(g->mode == 2); /* flight is a run when she is rested, a fast walk when not */
}

TEST_CASE("Grolmy: with her pace her speed changes at once, and nothing is worked out again while it stays the same")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    const auto turn = [&](int end) { /* returns her speed after it: the lower, the faster */
                                     g->a_end = end;
                                     g->flags &= ~CF_UPDATE;
                                     stunrun_high(g);
                                     if (g.has(CF_UPDATE)) {
                                         g.recompute();
                                     }
                                     return (int)g->speed;
    };

    const int walks = turn(20000);
    CHECK(turn(1000) == walks + 2); /* tired */
    CHECK(turn(20000) == walks);

    make_player({.name = "Foe", .x = ARENA_X + 12, .y = ARENA_Y + 10}); /* she sees them, and flees */
    CHECK(turn(20000) == walks - 2);
    REQUIRE(g->mode == 2);
    g->flags &= ~CF_UPDATE;
    stunrun_high(g);
    CHECK_FALSE(g.has(CF_UPDATE));
}

TEST_CASE("Grolmy: with no direction preferred she runs up first, the first of her four ways")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 12, .y = ARENA_Y + 10});

    StunrunData(g).set_seen(0, foe.nr());
    g->npc_state.stunrun.seen_time[0] = globals()->ticker;
    g->dir = DX_LEFTUP;
    g->a_end = 1000;
    stunrun_high(g);
    CHECK(g->goto_x == ARENA_X + 10);
    CHECK(g->goto_y == ARENA_Y + 9);
    CHECK(g->mode == 1);
}

TEST_CASE("Grolmy: a blocked way costs her, so she takes the free one")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 12, .y = ARENA_Y + 10});

    StunrunData(g).set_seen(0, foe.nr());
    g->npc_state.stunrun.seen_time[0] = globals()->ticker;
    g->dir = DX_LEFTUP;
    for (int dx = -1; dx <= 1; dx++) {
        Tile::at(ARENA_X + 10 + dx, ARENA_Y + 9)->flags |= MF_MOVEBLOCK; /* up is shut */
    }
    stunrun_high(g);
    CHECK(g->goto_y != ARENA_Y + 9);
    CHECK(g.is_walking());
}

TEST_CASE("Grolmy: with nowhere to run she turns on whoever attacked her")
{
    BlankWorld w;
    Character g = grolmy({SK_STUN}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 12, .y = ARENA_Y + 10});

    StunrunData(g).set_attacker(foe.nr());
    StunrunData(g).set_attacktime(globals()->ticker);
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            if (dx || dy) {
                Tile::at(ARENA_X + 10 + dx, ARENA_Y + 10 + dy)->flags |= MF_MOVEBLOCK;
            }
        }
    }
    stunrun_high(g);
    CHECK(g->attack_cn == foe.nr());
    CHECK_FALSE(g.is_walking());
}

TEST_CASE("Grolmy: she stuns the one she most wants to, with a delay before she helps or stuns again")
{
    BlankWorld w;
    Character g = grolmy({SK_STUN}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character weak = make_player({.name = "Weak", .x = ARENA_X + 17, .y = ARENA_Y + 10});

    g->skill[SK_STUN][ST_BARE] = 100;
    g.recompute();
    g->a_mana = g->mana[ST_TOTAL] * 1000;
    g->a_hp = g->hp[ST_TOTAL] * 1000;
    globals()->ticker = 1000;
    StunrunData(g).set_seen(0, weak.nr());
    g->npc_state.stunrun.seen_time[0] = 1000;
    StunrunData(g).set_attacker(weak.nr()); /* the one who attacked her counts five more: stun beats fleeing */
    StunrunData(g).set_attacktime(1000);
    stunrun_high(g);
    CHECK(cast(g).skill == SK_STUN);
    CHECK(cast(g).target == weak.nr());
    CHECK(StunrunData(g).slowtime() == 1000);
}

TEST_CASE("Grolmy: she helps a friend of her group who is hurt, with a heal first")
{
    BlankWorld w;
    Character g = grolmy({SK_HEAL}, {.x = ARENA_X + 10, .y = ARENA_Y + 10});
    Character friend_ = make_npc({.name = "Friend", .x = ARENA_X + 14, .y = ARENA_Y + 10});

    friend_->any.group = 9;
    friend_->a_hp = friend_->hp[ST_TOTAL] * 399;
    globals()->ticker = 2000;
    StunrunData(g).set_seen(0, friend_.nr());
    g->npc_state.stunrun.seen_time[0] = 2000;
    stunrun_high(g);
    CHECK(cast(g).skill == SK_HEAL);
    CHECK(cast(g).target == friend_.nr());
    CHECK(StunrunData(g).slowtime() == 2000);

    /* a friend who is not hurt is nobody to help */
    g->skill_nr = 0;
    g->any.queued_spells = 0;
    friend_->any.queued_spells = 0;
    friend_->a_hp = friend_->hp[ST_TOTAL] * 1000;
    StunrunData(g).set_seen(0, friend_.nr());
    g->npc_state.stunrun.seen_time[0] = 2000;
    stunrun_high(g);
    CHECK(cast(g).skill == 0);
}

namespace {

/* Grolmy in the middle of a field, who knows of this one now */
struct OpenField {
    BlankWorld w;
    Character g;
    static constexpr int X = ARENA_X + 10, Y = ARENA_Y + 10;

    explicit OpenField(std::initializer_list<int> known = {}) : g(grolmy(known, {.x = X, .y = Y}))
    {
        globals()->ticker = 5000;
        g->dir = DX_LEFTUP; /* none of the four ways she runs */
    }
    void knows(int place, Character c)
    {
        StunrunData(g).set_seen(place, c.nr());
        g->npc_state.stunrun.seen_time[place] = 5000;
    }
    void saw_hurt(int place, Character c)
    {
        StunrunData(g).set_hurt(place, c.nr());
        g->npc_state.stunrun.hurt_time[place] = 5000;
    }
    void attacked_by(Character c)
    {
        StunrunData(g).set_attacker(c.nr());
        StunrunData(g).set_attacktime(5000);
    }
    Character foe(int dx, int dy, int resist = 0)
    {
        Character c = make_player({.name = "Foe", .x = X + dx, .y = Y + dy});
        c->skill[SK_RESIST][ST_TOTAL] = (unsigned char)resist;
        return c;
    }
    Character ally(int dx, int dy)
    {
        Character c = make_npc({.name = "Ally", .x = X + dx, .y = Y + dy});
        c->any.group = 9;
        return c;
    }
    /* where she goes this turn */
    std::pair<int, int> runs()
    {
        stunrun_high(g);
        return g.is_walking() ? std::pair{g->goto_x - X, g->goto_y - Y} : std::pair{0, 0};
    }
};

using Way = std::pair<int, int>;

} // namespace

TEST_CASE("Grolmy: she runs straight away from an enemy near her, whatever side he comes from")
{
    for (auto [dx, dy] : {Way{3, 0}, {-3, 0}, {0, 3}, {0, -3}}) {
        INFO("enemy at ", dx, ",", dy);
        OpenField f;
        f.knows(0, f.foe(dx, dy));
        /* on open ground every way but his is as good: a friend on the other side decides */
        f.knows(1, f.ally(-3 * dx, -3 * dy));
        CHECK(f.runs() == Way{-dx / 3, -dy / 3});
        CHECK(f.g->mode == 2);
    }
}

TEST_CASE("Grolmy: between two ways as good she takes the one she faces")
{
    const struct {
        int face, from_x, from_y;
        Way way;
    } rows[] = {
            {DX_UP, 7, 7, {0, -1}}, {DX_LEFT, 7, 7, {-1, 0}}, {DX_DOWN, -7, -7, {0, 1}}, {DX_RIGHT, -7, -7, {1, 0}}};

    for (const auto &r : rows) {
        INFO("facing ", r.face);
        OpenField f;
        f.attacked_by(f.foe(r.from_x, r.from_y, 250)); /* she cannot stun him */
        f.g->dir = (unsigned char)r.face;
        const Way to = f.runs();
        INFO("to ", to.first, ",", to.second);
        CHECK(to == r.way);
    }
}

TEST_CASE("Grolmy: with the tile ahead taken she goes past it, first to one side, then to the other")
{
    const struct {
        int dx, dy; /* the enemy's side */
        Way ahead, first, second;
    } rows[] = {{0, 3, {0, -1}, {1, -1}, {-1, -1}},
                {0, -3, {0, 1}, {1, 1}, {-1, 1}},
                {3, 0, {-1, 0}, {-1, 1}, {-1, -1}},
                {-3, 0, {1, 0}, {1, 1}, {1, -1}}};

    for (const auto &r : rows) {
        INFO("enemy at ", r.dx, ",", r.dy);
        OpenField f;
        f.knows(0, f.foe(r.dx, r.dy));
        for (int k = 1; k <= 3; k++) { /* she wants to go there all the same */
            f.knows(k, f.ally(-r.dx / 3 * (4 + k), -r.dy / 3 * (4 + k)));
        }
        auto shut = [&](Way way) {
            Tile::at(OpenField::X + way.first, OpenField::Y + way.second)->flags |= MF_MOVEBLOCK;
        };
        CHECK(f.runs() == r.ahead);
        shut(r.ahead);
        CHECK(f.runs() == r.first);
        shut(r.first);
        const Way to = f.runs();
        INFO("to ", to.first, ",", to.second);
        CHECK(to == r.second);
    }
}

TEST_CASE("Grolmy: an attacker she cannot stun makes her run, one she can she stuns")
{
    for (bool seen : {true, false}) {
        for (int resist : {0, 250}) {
            INFO("seen ", seen, " resistance ", resist);
            OpenField f({SK_STUN});
            Character foe = f.foe(7, 0, resist);
            f.g->skill[SK_STUN][ST_TOTAL] = 100;
            for (int place = 0; place < 20; place++) { /* she saw him come */
                StunrunData(f.g).set_seen(place, 0);
            }
            if (seen) {
                f.knows(0, foe);
            }
            f.attacked_by(foe);
            f.runs();
            CHECK(cast(f.g).skill == (resist ? 0 : SK_STUN));
            CHECK(f.g.is_walking() == (resist != 0));
        }
    }
}

TEST_CASE("Grolmy: an enemy right beside her she stuns when she can, else she runs")
{
    for (int resist : {0, 250}) {
        INFO("resistance ", resist);
        OpenField f({SK_STUN});
        Character foe = f.foe(1, 0, resist);
        f.g->skill[SK_STUN][ST_TOTAL] = 100;
        f.knows(0, foe);
        f.runs();
        CHECK(cast(f.g).skill == (resist ? 0 : SK_STUN));
        CHECK(f.g.is_walking() == (resist != 0));
    }
}

TEST_CASE("Grolmy: one stunned already is not stunned again")
{
    OpenField f({SK_STUN});
    Character foe = f.foe(7, 0);

    f.g->skill[SK_STUN][ST_TOTAL] = 100;
    f.knows(0, foe);
    f.saw_hurt(0, foe);
    spell_on(foe, SK_STUN);
    f.runs();
    CHECK(cast(f.g).skill == 0);
}

TEST_CASE("Grolmy: of two enemies she stuns the one she saw fighting, else the nearer; when stunning fails she curses")
{
    for (int fought : {-1, 0, 1}) {
        INFO("fought ", fought);
        OpenField f({SK_STUN});
        Character a = f.foe(9, 0), b = f.foe(0, 8);
        f.g->skill[SK_STUN][ST_TOTAL] = 100;
        f.knows(0, a);
        f.knows(1, b);
        if (fought >= 0) {
            f.saw_hurt(4, fought ? b : a);
        }
        f.runs();
        if (fought < 0) {
            CHECK(cast(f.g).skill == 0); /* no reason to stun anybody yet */
        } else {
            CHECK(cast(f.g).skill == SK_STUN);
            CHECK(cast(f.g).target == (fought ? b : a).nr());
        }
    }
    OpenField f({SK_CURSE});
    Character a = f.foe(9, 0), b = f.foe(0, 8);
    f.g->skill[SK_STUN][ST_TOTAL] = 100;
    f.knows(0, a);
    f.knows(1, b);
    f.saw_hurt(0, a);
    f.saw_hurt(1, b);
    f.runs();
    CHECK(cast(f.g).skill == SK_CURSE);
    CHECK(cast(f.g).target == b.nr());
}

TEST_CASE("Grolmy: a friend who was attacked she heals when he is hurt, else blesses, protects or enhances, as she can")
{
    const struct {
        const char *name;
        std::initializer_list<int> known;
        int life, spell; /* of a thousand */
    } rows[] = {{"heals the hurt", {SK_HEAL, SK_BLESS}, 399, SK_HEAL},
                {"blesses the healthy", {SK_HEAL, SK_BLESS}, 400, SK_BLESS},
                {"cannot heal", {SK_BLESS, SK_PROTECT}, 399, SK_BLESS},
                {"protects", {SK_PROTECT, SK_ENHANCE}, 1000, SK_PROTECT},
                {"enhances", {SK_ENHANCE}, 1000, SK_ENHANCE},
                {"cannot do anything", {}, 1000, 0}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        OpenField f(r.known);
        Character friend_ = f.ally(4, 0);
        for (int sk : r.known) { /* she has them herself already */
            if (sk != SK_HEAL) {
                spell_on(f.g, sk);
                f.g->spell[sk % MAXSPELL] = f.g->spell[0];
            }
        }
        friend_->a_hp = friend_->hp[ST_TOTAL] * r.life;
        f.knows(0, friend_);
        f.saw_hurt(0, friend_);
        f.runs();
        CHECK(cast(f.g).skill == r.spell);
        if (r.spell) {
            CHECK(cast(f.g).target == friend_.nr());
        }
        CHECK(StunrunData(f.g).slowtime() == 5000);
    }
}

TEST_CASE("Grolmy: without mana she thinks of running before anything else")
{
    for (bool tired : {false, true}) {
        INFO("tired ", tired);
        OpenField f({SK_STUN});
        Character foe = f.foe(5, 0);
        f.g->skill[SK_STUN][ST_TOTAL] = 100;
        f.knows(0, foe);
        f.saw_hurt(0, foe); /* she wants to stun him with three points, and to run with one */
        if (tired) {
            f.g->a_mana = f.g->mana[ST_TOTAL] * 124;
        }
        f.runs();
        CHECK(f.g.is_walking() == tired);
        CHECK((cast(f.g).skill == SK_STUN) == !tired);
    }
}

TEST_CASE("Grolmy: forgotten after two seconds: what she saw, who was hurt and who attacked her")
{
    BlankWorld w;
    Character g = grolmy();

    globals()->ticker = 100;
    StunrunData(g).set_seen(0, 4);
    g->npc_state.stunrun.seen_time[0] = 100 - seconds(2);
    StunrunData(g).set_seen(1, 5);
    g->npc_state.stunrun.seen_time[1] = 100 - seconds(2) - 1;
    StunrunData(g).set_hurt(0, 6);
    g->npc_state.stunrun.hurt_time[0] = 100 - seconds(2) - 1;
    StunrunData(g).set_hurt(1, 7);
    g->npc_state.stunrun.hurt_time[1] = 100;
    StunrunData(g).set_attacker(8);
    StunrunData(g).set_attacktime(100 - seconds(2) - 1);
    StunrunData(g).set_hometime(1000000);
    stunrun_high(g);
    CHECK(StunrunData(g).seen(0) == 4);
    CHECK(StunrunData(g).seen(1) == 0);
    CHECK(StunrunData(g).hurt(0) == 0);
    CHECK(StunrunData(g).hurt(1) == 7);
    CHECK(StunrunData(g).attacker() == 0);
}

TEST_CASE("Grolmy: at home she drops what she holds, and after an hour with nobody of another group in her rooms she "
          "sets out")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = 217, .y = 349});
    Item held = Grave::thing(0, 0);

    g.hand().hold(held);
    held->carried = (unsigned)g.nr();
    globals()->ticker = hours(2);
    StunrunData(g).set_hometime(0);
    stunrun_high(g);
    CHECK(held->used == USE_EMPTY);
    CHECK(g.hand().empty());
    CHECK(StunrunData(g).hometime() == globals()->ticker); /* the clock starts */
    CHECK(StunrunData(g).state() == 0);

    globals()->ticker += hours(1); /* exactly an hour: not yet */
    stunrun_high(g);
    CHECK(StunrunData(g).state() == 0);
    globals()->ticker++;
    stunrun_high(g);
    CHECK(StunrunData(g).state() == 1);
    CHECK(StunrunData(g).hometime() == globals()->ticker);
}

TEST_CASE("Grolmy: someone of another group in her rooms keeps her at home another hour")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = 217, .y = 349});
    Character guest = make_player({.name = "Guest", .x = 222, .y = 325});

    globals()->ticker = hours(2);
    StunrunData(g).set_hometime(1);
    stunrun_high(g);
    CHECK(StunrunData(g).state() == 0);
    CHECK(StunrunData(g).hometime() == globals()->ticker);
    REQUIRE(guest);
}

TEST_CASE(
        "Grolmy: on her way out she takes the key in her hand and walks to the entrance, slowly while inside her rooms")
{
    BlankWorld w;

    define_item_template(IT_GROLMLABKEY, {.name = "key"});
    Character g = grolmy({}, {.x = 220, .y = 340});

    StunrunData(g).set_state(1);
    StunrunData(g).set_hometime(globals()->ticker + hours(5));
    globals()->ticker = seconds(100);
    StunrunData(g).set_slowtime(0);
    stunrun_high(g);
    CHECK(g.hand().item());
    CHECK(g.hand().item()->temp == IT_GROLMLABKEY);
    CHECK(g->goto_x == 264);
    CHECK(g->goto_y == 317);
    CHECK(StunrunData(g).slowtime() == 0); /* inside her rooms (x up to 232): no slow-down */

    /* beyond x = 232 she waits ten seconds between steps */
    game().map.remove(g);
    REQUIRE(g.place_at(240, 330));
    g.stop_walking();
    stunrun_high(g);
    CHECK(StunrunData(g).slowtime() == globals()->ticker);
    g.stop_walking();
    stunrun_high(g);
    CHECK_FALSE(g.is_walking()); /* waiting */
}

TEST_CASE("Grolmy: near the entrance she turns for home, and home reached she counts a run survived")
{
    BlankWorld w;
    Character g = grolmy({}, {.x = 260, .y = 317});

    StunrunData(g).set_state(1);
    StunrunData(g).set_hometime(globals()->ticker + hours(5));
    globals()->ticker = seconds(100);
    stunrun_high(g);
    CHECK(StunrunData(g).state() == 2);
    CHECK(StunrunData(g).hometime() == globals()->ticker);
    stunrun_high(g);
    CHECK(g->goto_x == 217);
    CHECK(g->goto_y == 349);

    game().map.remove(g);
    REQUIRE(g.place_at(218, 349));
    g->npc_state.stunrun.runs = 3;
    stunrun_high(g);
    CHECK(StunrunData(g).state() == 0);
    CHECK(StunrunData(g).runs() == 4);
}

/* ---- the monsters attacking the city, Malte, unknown brains and the city guards' sight ---- */

namespace {

Character attacker_npc(const CharSpec &spec = {})
{
    Character c = caster({}, spec);

    c->npc.special = NSP_CITYATTACK;
    c->any.group = 27;
    return c;
}

} // namespace

TEST_CASE("city attackers: being hit or seeing a fight changes nothing; seeing someone makes the nearer enemy their "
          "target")
{
    BlankWorld w;
    Character c = attacker_npc();
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 6});
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    c->attack_cn = 0; /* placing the players beside it made it notice them */
    c.stop_walking();
    CHECK(npc_brain(NSP_CITYATTACK).on_got_hit(c.as_npc(), a, 5));
    CHECK(c->attack_cn == 0);
    CHECK(npc_brain(NSP_CITYATTACK).on_got_miss(c.as_npc(), a));
    CHECK(npc_brain(NSP_CITYATTACK).on_see_hit(c.as_npc(), a, b));
    CHECK(npc_brain(NSP_CITYATTACK).on_see_miss(c.as_npc(), a, b));
    CHECK(c->attack_cn == 0);

    CHECK(npc_brain(NSP_CITYATTACK).on_see(c.as_npc(), far));
    CHECK(c->attack_cn == 0);
    c.walk_to(8, ARENA_Y);
    CHECK(npc_brain(NSP_CITYATTACK).on_see(c.as_npc(), b));
    CHECK(c->attack_cn == b.nr());
    CHECK_FALSE(c.is_walking());
    CHECK(npc_brain(NSP_CITYATTACK).on_see(c.as_npc(), a)); /* the nearer */
    CHECK(c->attack_cn == a.nr());
    CHECK(npc_brain(NSP_CITYATTACK).on_see(c.as_npc(), b)); /* the farther: no change */
    CHECK(c->attack_cn == a.nr());
}

TEST_CASE("city attackers: members of their own group are not taken for enemies")
{
    BlankWorld w;
    Character c = attacker_npc();
    Character mate = make_npc({.name = "Mate", .x = ARENA_X + 2});

    mate->any.group = 27;
    c->attack_cn = 0;
    npc_brain(NSP_CITYATTACK).on_see(c.as_npc(), mate);
    CHECK(c->attack_cn == 0);
}

TEST_CASE("city attackers: they heal and bless themselves, run when fighting, and blast when losing")
{
    BlankWorld w;
    Character c = caster({SK_HEAL, SK_BLAST}, {.mana = 100});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    c->npc.special = NSP_CITYATTACK;
    c->a_hp = c->hp[ST_TOTAL] * 500;
    CHECK(npc_brain(NSP_CITYATTACK).high(c.as_npc()));
    CHECK(cast(c).skill == SK_HEAL);

    c->a_hp = c->hp[ST_TOTAL] * 1000;
    c->a_end = 20000;
    c->mode = 0;
    CHECK_FALSE(npc_brain(NSP_CITYATTACK).high(c.as_npc()));
    CHECK(c->mode == 1);
    c->attack_cn = (unsigned short)foe.nr();
    npc_brain(NSP_CITYATTACK).high(c.as_npc());
    CHECK(c->mode == 2);
    c->a_end = 10000;
    npc_brain(NSP_CITYATTACK).high(c.as_npc());
    CHECK(c->mode == 0);

    /* a fight that is being lost: blast */
    c->attack_cn = (unsigned short)foe.nr();
    c->a_hp = c->hp[ST_TOTAL] * 600;
    c->skill_nr = 0;
    c->any.queued_spells = 0;
    c->skill[SK_BLAST][ST_BARE] = 100;
    c.recompute();
    c->a_hp = c->hp[ST_TOTAL] * 600 - 1;
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    c->skill[SK_HEAL][ST_BARE] = 0;
    CHECK(npc_brain(NSP_CITYATTACK).high(c.as_npc()));
    CHECK(cast(c).skill == SK_BLAST);
}

TEST_CASE("city attackers: along their way each stop is walked to until they are within two tiles, then the state "
          "moves on")
{
    struct Row {
        int state, x, y;
    };
    const Row rows[] = {{0, 456, 356}, {1, 447, 356}, {2, 447, 362}, {3, 474, 362}, {5, 486, 362},
                        {6, 509, 362}, {7, 526, 362}, {8, 531, 386}, {9, 534, 403}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = attacker_npc({.x = r.x - 20 > 1 ? r.x - 20 : r.x + 20, .y = r.y});

        INFO("state ", r.state);
        CityAttackData(c).set_state(r.state);
        npc_brain(NSP_CITYATTACK).low(c.as_npc());
        CHECK(c->goto_x == r.x);
        CHECK(c->goto_y == r.y);
        CHECK(CityAttackData(c).state() == r.state);
        CHECK(CityAttackData(c).failedmoves() == 1);

        /* there: on to the next, the failures forgotten */
        game().map.remove(c);
        REQUIRE(c.place_at(r.x + 2, r.y + 2));
        c.stop_walking();
        npc_brain(NSP_CITYATTACK).low(c.as_npc());
        CHECK(CityAttackData(c).state() == r.state + 1);
        CHECK(CityAttackData(c).failedmoves() == 0);
    }
}

TEST_CASE("city attackers: a stop that is blocked is tried again at the tiles round it, one after another")
{
    BlankWorld w;
    Character c = attacker_npc({.x = 440, .y = 356});

    CityAttackData(c).set_state(1); /* (447, 356) */
    Tile::at(447, 356)->flags |= MF_MOVEBLOCK;
    npc_brain(NSP_CITYATTACK).low(c.as_npc());
    CHECK(c->goto_x == 447); /* the nearest free tile: one row down */
    CHECK(c->goto_y == 357);
    CHECK(CityAttackData(c).failedmoves() == 1);

    /* with that one blocked too the next: beside it in y, then in x, then askew, further and further */
    const int around[][2] = {{0, 1},  {0, -1},  {0, 2},  {0, -2},  {1, 0},  {-1, 0},  {1, 1},  {-1, 1},
                             {1, -1}, {-1, -1}, {1, 2},  {-1, 2},  {1, -2}, {-1, -2}, {2, 0},  {-2, 0},
                             {2, 1},  {-2, 1},  {2, -1}, {-2, -1}, {2, 2},  {-2, 2},  {2, -2}, {-2, -2}};

    for (const auto &t : around) {
        INFO("tile ", t[0], ",", t[1]);
        CityAttackData(c).set_failedmoves(0);
        npc_brain(NSP_CITYATTACK).low(c.as_npc());
        CHECK(c->goto_x == 447 + t[0]);
        CHECK(c->goto_y == 356 + t[1]);
        Tile::at(447 + t[0], 356 + t[1])->flags |= MF_MOVEBLOCK;
    }
    c.stop_walking();
    CityAttackData(c).set_failedmoves(3);
    npc_brain(NSP_CITYATTACK).low(c.as_npc());
    CHECK_FALSE(c.is_walking()); /* none is free: it begins anew */
    CHECK(CityAttackData(c).failedmoves() == 0);
}

TEST_CASE("city attackers: they wait at the fifth state for the first twenty ticks of each eight hours")
{
    BlankWorld w;
    Character c = attacker_npc();

    CityAttackData(c).set_state(4);
    globals()->mdtime = 28800 * 2 + 20;
    npc_brain(NSP_CITYATTACK).low(c.as_npc());
    CHECK(CityAttackData(c).state() == 4);
    globals()->mdtime = 28800 * 2 + 19;
    npc_brain(NSP_CITYATTACK).low(c.as_npc());
    CHECK(CityAttackData(c).state() == 5);
}

TEST_CASE("Malte: when hit he turns on the one who hit him if that one is nearer than who he fights")
{
    BlankWorld w;
    Character m = caster({}, {.name = "Malte"});
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 6});

    m->npc.special = NSP_MALTE;
    m->any.group = 27;
    CHECK(npc_brain(NSP_MALTE).on_got_hit(m.as_npc(), b, 3));
    CHECK(m->attack_cn == b.nr());
    CHECK(npc_brain(NSP_MALTE).on_got_miss(m.as_npc(), a));
    CHECK(m->attack_cn == a.nr());
    CHECK(npc_brain(NSP_MALTE).high(m.as_npc()) == 0);
}

TEST_CASE(
        "Malte: freed, he thanks his saver in seven steps with waits between, hands over a coin part and recalls away")
{
    BlankWorld w;
    define_item_template(IT_BSCOIN_EMPTY, {.name = "coin"});
    Character m = caster({}, {.name = "Malte"});
    Character saver = make_player({.name = "Saver", .x = ARENA_X + 2});
    Listener ear(MAXPLAYER - 1);

    ear.attach(saver.nr());
    m->npc.special = NSP_MALTE;
    MalteData(m).set_saver(saver.nr());
    MalteData(m).set_state(0);
    MalteData(m).set_timer(0);
    globals()->ticker = 1000;

    npc_brain(NSP_MALTE).low(m.as_npc());
    CHECK(MalteData(m).state() == 1);
    CHECK(MalteData(m).timer() == 1000 + TICKS * 8);
    CHECK(m->misc_action == DR_TURN);
    CHECK(m->misc_target1 == m->x);
    CHECK(m->misc_target2 == m->y + 1); /* he faces down */
    CHECK(all_told(ear).find("Thank you so much for saving me, Saver!") != std::string::npos);

    /* not before the timer */
    globals()->ticker = 1000 + TICKS * 8 - 1;
    npc_brain(NSP_MALTE).low(m.as_npc());
    CHECK(MalteData(m).state() == 1);

    const int waits[] = {8, 5, 8, 8, 6};

    for (int k = 0; k < 5; k++) {
        globals()->ticker = MalteData(m).timer();
        npc_brain(NSP_MALTE).low(m.as_npc());
        CHECK(MalteData(m).state() == 2 + k);
        CHECK(MalteData(m).timer() == globals()->ticker + TICKS * waits[k]);
        if (k == 1) {
            CHECK(m.hand().item());
            CHECK(m.hand().item()->temp == IT_BSCOIN_EMPTY);
            CHECK(m->misc_action == DR_GIVE);
            CHECK(m->misc_target1 == saver.nr());
        }
    }

    /* the last line: he is gone and the script goes no further */
    globals()->ticker = MalteData(m).timer();
    npc_brain(NSP_MALTE).low(m.as_npc());
    CHECK(m->used == USE_EMPTY);
    const std::string said = all_told(ear);

    CHECK(said.find("Good luck my friend. And thank you for freeing me!") != std::string::npos);
}

TEST_CASE("unknown brains: log and do nothing, for the high and low driver and every message")
{
    BlankWorld w;
    Character c = caster({});

    c->npc.special = 77;
    const NpcBrain &b = npc_brain(77);

    CHECK(b.high(c.as_npc()) == 0);
    b.low(c.as_npc());
    CHECK(b.msg(c.as_npc(), 1, 2, 3, 4, 5) == 0);
    CHECK(b.msg(c.as_npc(), NT_GOTHIT, 1, 2, 0, 0) == 0);
}

TEST_CASE("the city guards' eye: a monster of group 27 in sight is shouted about to the other guards and to the "
          "players, every three minutes")
{
    BlankWorld w;
    Character guard = caster({}, {.name = "Guard"});
    Character helper = caster({}, {.name = "Helper", .x = ARENA_X + 10});
    Character monster = make_npc({.name = "Monster", .x = ARENA_X + 3});
    Character pl = make_player({.name = "Pl", .x = ARENA_X + 5});
    Listener ear(MAXPLAYER - 1);

    ear.attach(pl.nr());
    guard->npc.special_sub = NSS_CITYGUARD;
    guard->npc.shout_code = 6;
    helper->npc.help_code = 6;
    monster->any.group = 27;
    globals()->ticker = 9000;
    guard->npc_state.shout_time = 0;
    CHECK(npc_sight(NSS_CITYGUARD)->see(guard.as_npc(), monster) == 0);
    CHECK(guard->npc_state.shout_time == 9000);
    CHECK(helper->npc_state.shout_time == 9000);
    CHECK(all_told(ear).find("The monsters are approaching the city! Alert!") != std::string::npos);

    /* again soon: quiet */
    globals()->ticker = 9000 + minutes(3);
    CHECK(npc_sight(NSS_CITYGUARD)->see(guard.as_npc(), monster) == 0);
    CHECK(all_told(ear).find("Alert") == std::string::npos);
    globals()->ticker++;
    CHECK(npc_sight(NSS_CITYGUARD)->see(guard.as_npc(), monster) == 0);
    CHECK(all_told(ear).find("Alert") != std::string::npos);

    /* the outpost's guard has other words; others than group 27 are not shouted at */
    guard->npc_state.shout_time = 0;
    CHECK(npc_sight(NSS_OUTPOSTGUARD)->see(guard.as_npc(), monster) == 0);
    CHECK(all_told(ear).find("approaching the outpost! Alert!") != std::string::npos);
    guard->npc_state.shout_time = 0;
    monster->any.group = 4;
    npc_sight(NSS_CITYGUARD)->see(guard.as_npc(), monster);
    CHECK(guard->npc_state.shout_time == 0);
}

/* ---- walking, picking up, using, attacking and giving: the NPC's own movements ---- */

namespace {

/* which action the character has just started (what start_toward_front put in status2) */
int started_action(Character c)
{
    return c->status2;
}

/* an NPC standing still at the arena's middle, facing right */
Character walker(int x = ARENA_X, int y = ARENA_Y, int dir = DX_RIGHT)
{
    Character c = caster({}, {.name = "Walker", .x = x, .y = y});

    c->dir = (unsigned char)dir;
    return c;
}

} // namespace

TEST_CASE("walking: standing on the spot is arriving")
{
    BlankWorld w;
    Character c = walker();

    CHECK(c.go_to(ARENA_X, ARENA_Y, 0, 0, 0) == 1);
}

TEST_CASE("walking: a failed last step is reported once as a failure and forgotten")
{
    BlankWorld w;
    Character c = walker();

    c->cerrno = ERR_FAILED;
    CHECK(c.go_to(ARENA_X + 5, ARENA_Y, 0, 0, 0) == -1);
    CHECK(c->cerrno == ERR_NONE);
    CHECK(c.go_to(ARENA_X + 5, ARENA_Y, 0, 0, 0) == 0);
}

TEST_CASE("walking: a place found unreachable stays so for a second, only for that place")
{
    BlankWorld w;
    Character c = walker();

    globals()->ticker = 1000;
    c->unreach = 1000 + TICKS;
    c->unreachx = ARENA_X + 5;
    c->unreachy = ARENA_Y;
    CHECK(c.go_to(ARENA_X + 5, ARENA_Y, 0, 0, 0) == -1);
    CHECK(c.go_to(ARENA_X + 6, ARENA_Y, 0, 0, 0) == 0);
    globals()->ticker = 1000 + TICKS; /* the second is over */
    c->dir = DX_RIGHT;
    CHECK(c.go_to(ARENA_X + 5, ARENA_Y, 0, 0, 0) == 0);
}

TEST_CASE("walking: a place that cannot be reached is remembered as such for a second")
{
    BlankWorld w;
    Character c = walker();

    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            if (dx || dy) {
                Tile::at(ARENA_X + 8 + dx, ARENA_Y + dy)->flags |= MF_MOVEBLOCK;
            }
        }
    }
    Tile::at(ARENA_X + 8, ARENA_Y)->flags |= MF_MOVEBLOCK;
    globals()->ticker = 500;
    CHECK(c.go_to(ARENA_X + 8, ARENA_Y, 0, 0, 0) == -1);
    CHECK(c->unreach == 500 + TICKS);
    CHECK(c->unreachx == ARENA_X + 8);
    CHECK(c->unreachy == ARENA_Y);
}

TEST_CASE("walking: it turns first to the way it is going, then walks, in each of the eight ways")
{
    struct Row {
        int dir, dx, dy;
    };
    const Row rows[] = {{DX_RIGHT, 5, 0},     {DX_LEFT, -5, 0},    {DX_DOWN, 0, 5},      {DX_UP, 0, -5},
                        {DX_RIGHTDOWN, 5, 5}, {DX_RIGHTUP, 5, -5}, {DX_LEFTDOWN, -5, 5}, {DX_LEFTUP, -5, -5}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker(ARENA_X, ARENA_Y, r.dir == DX_UP ? DX_DOWN : DX_UP);

        INFO("direction ", r.dir);
        CHECK(c.go_to(ARENA_X + r.dx, ARENA_Y + r.dy, 0, 0, 0) == 0);
        CHECK(c->status != 0); /* turning */
        CHECK(c->tox == c->x);
        c->status = 0;
        c->dir = (unsigned char)r.dir;
        CHECK(c.go_to(ARENA_X + r.dx, ARENA_Y + r.dy, 0, 0, 0) == 0);
        CHECK(c->status != 0);
        CHECK(c->tox == ARENA_X + (r.dx > 0) - (r.dx < 0));
        CHECK(c->toy == ARENA_Y + (r.dy > 0) - (r.dy < 0));
    }
}

TEST_CASE("walking: a shut door straight ahead is opened, not walked into, in each of the four directions")
{
    struct Row {
        int dir, dx, dy;
    };
    const Row rows[] = {{DX_RIGHT, 1, 0}, {DX_LEFT, -1, 0}, {DX_DOWN, 0, 1}, {DX_UP, 0, -1}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker(ARENA_X, ARENA_Y, r.dir);
        Item door = make_item({.name = "door",
                               .flags = IF_USE | IF_MOVEBLOCK,
                               .driver = IDR_DOOR,
                               .x = ARENA_X + r.dx,
                               .y = ARENA_Y + r.dy});

        INFO("direction ", r.dir);
        CHECK(c.go_to(ARENA_X + 4 * r.dx, ARENA_Y + 4 * r.dy, 0, 0, 0) == 0);
        CHECK(started_action(c) == ACT_USE);
        door->active = 1; /* open: just walk through */
        c->status = 0;
        c->status2 = 0;
        c.go_to(ARENA_X + 4 * r.dx, ARENA_Y + 4 * r.dy, 0, 0, 0);
        CHECK(started_action(c) != ACT_USE);
    }
}

TEST_CASE("dropping: nothing in the hand is a failure; next to the spot it turns to face it, then drops")
{
    struct Row {
        int dx, dy, face;
    };
    /* the NPC stands at (dx, dy) from the spot and must face it */
    const Row rows[] = {{-1, 0, DX_RIGHT}, {1, 0, DX_LEFT}, {0, -1, DX_DOWN}, {0, 1, DX_UP}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker(ARENA_X + r.dx, ARENA_Y + r.dy, r.face == DX_UP ? DX_DOWN : DX_UP);

        INFO("from ", r.dx, ",", r.dy);
        CHECK(c.go_drop(ARENA_X, ARENA_Y) == -1); /* nothing to drop */
        carry_item(c, Carried::hand);
        CHECK(c.go_drop(ARENA_X, ARENA_Y) == 0);
        CHECK(c->status != 0);
        CHECK(started_action(c) != ACT_DROP);
        c->dir = (unsigned char)r.face;
        CHECK(c.go_drop(ARENA_X, ARENA_Y) == 1);
        CHECK(started_action(c) == ACT_DROP);
    }
}

TEST_CASE("dropping: from afar it walks to the spot; a failed step is a failure")
{
    BlankWorld w;
    Character c = walker();

    carry_item(c, Carried::hand);
    CHECK(c.go_drop(ARENA_X + 10, ARENA_Y) == 0);
    c->cerrno = ERR_FAILED;
    CHECK(c.go_drop(ARENA_X + 10, ARENA_Y) == -1);
    CHECK(c->cerrno == ERR_NONE);
}

TEST_CASE("going to pick up or use: walks there first, does it when it is there; picking up needs an empty hand")
{
    BlankWorld w;
    Character c = walker();

    CHECK(c.go_pick_up(ARENA_X + 8, ARENA_Y) == 0); /* walking */
    CHECK(c.go_use(ARENA_X + 8, ARENA_Y) == 0);
    carry_item(c, Carried::hand);
    CHECK(c.go_pick_up(ARENA_X + 8, ARENA_Y) == -1); /* hands full */
    CHECK(c.go_use(ARENA_X + 8, ARENA_Y) == 0);      /* using does not mind */
    c->cerrno = ERR_FAILED;
    CHECK(c.go_use(ARENA_X + 8, ARENA_Y) == -1);

    c->dir = DX_RIGHT;
    c->status2 = 0;
    CHECK(c.go_use(ARENA_X + 1, ARENA_Y) == 1);
    CHECK(started_action(c) == ACT_USE);
}

TEST_CASE("attacking: not a character that is gone, unseen, itself, a body or turned to stone")
{
    BlankWorld w;
    Character c = walker();
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 1});
    Character far = make_player({.name = "Far", .x = ARENA_X + 90});

    CHECK(c.go_attack(far) == -1);
    CHECK(c.go_attack(c) == -1);
    foe->flags |= CF_STONED;
    CHECK(c.go_attack(foe) == -1);
    foe->flags &= ~CF_STONED;
    foe->flags |= CF_BODY;
    CHECK(c.go_attack(foe) == -1);
    foe->flags &= ~CF_BODY;
    c->cerrno = ERR_FAILED;
    CHECK(c.go_attack(foe) == -1);
    CHECK(c->cerrno == ERR_NONE);
    foe->used = USE_EMPTY;
    CHECK(c.go_attack(foe) == -1);
}

TEST_CASE("attacking: beside the foe it turns to face him, then hits; each of the four sides")
{
    struct Row {
        int dx, dy, face;
    };
    const Row rows[] = {{1, 0, DX_RIGHT}, {-1, 0, DX_LEFT}, {0, 1, DX_DOWN}, {0, -1, DX_UP}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker(ARENA_X, ARENA_Y, r.face == DX_UP ? DX_DOWN : DX_UP);
        Character foe = make_player({.name = "Foe", .x = ARENA_X + r.dx, .y = ARENA_Y + r.dy});

        INFO("foe at ", r.dx, ",", r.dy);
        c->flags |= CF_SIMPLE;
        c->status2 = 77; /* no action started yet */
        CHECK(c.go_attack(foe) == 0);
        CHECK(c->status != 0);
        CHECK(started_action(c) == 77);
        c->dir = (unsigned char)r.face;
        CHECK(c.go_attack(foe) == 1);
        CHECK(started_action(c) == ACT_ATTACK); /* a simple character always makes the plain blow */
    }
}

TEST_CASE("attacking: a foe on the diagonal is stepped to; one far away is chased by where it is going")
{
    BlankWorld w;
    Character c = walker();
    Character diag = make_player({.name = "Diag", .x = ARENA_X + 1, .y = ARENA_Y + 1});

    CHECK(c.go_attack(diag) == 0);
    game().map.remove(diag);
    Character far = make_player({.name = "Far", .x = ARENA_X + 12, .y = ARENA_Y});

    far->tox = (unsigned short)(ARENA_X + 13);
    far->toy = ARENA_Y;
    c->dir = DX_RIGHT;
    c->status = 0;
    CHECK(c.go_attack(far) == 0);
    CHECK(c->tox == ARENA_X + 1); /* it walks toward him */
}

TEST_CASE("giving: with nothing in the hand it is done; beside the one to give to it turns, then gives; elsewhere it "
          "walks")
{
    struct Row {
        int dx, dy, face;
    };
    const Row rows[] = {{1, 0, DX_RIGHT}, {-1, 0, DX_LEFT}, {0, 1, DX_DOWN}, {0, -1, DX_UP}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker(ARENA_X, ARENA_Y, r.face == DX_UP ? DX_DOWN : DX_UP);
        Character to = make_player({.name = "To", .x = ARENA_X + r.dx, .y = ARENA_Y + r.dy});

        INFO("receiver at ", r.dx, ",", r.dy);
        CHECK(c.go_give(to) == 1); /* nothing to give */
        carry_item(c, Carried::hand);
        CHECK(c.go_give(to) == 0);
        CHECK(c->status != 0);
        CHECK(started_action(c) != ACT_GIVE);
        c->dir = (unsigned char)r.face;
        CHECK(c.go_give(to) == 0);
        CHECK(started_action(c) == ACT_GIVE);
    }
    BlankWorld w;
    Character c = walker();
    Character far = make_player({.name = "Far", .x = ARENA_X + 10});

    carry_item(c, Carried::hand);
    CHECK(c.go_give(far) == 0);
    CHECK(c.go_give(c) == -1);
    c->cerrno = ERR_FAILED;
    CHECK(c.go_give(far) == -1);
    Character diag = make_player({.name = "Diag", .x = ARENA_X + 1, .y = ARENA_Y + 1});

    c->cerrno = ERR_NONE;
    CHECK(c.go_give(diag) == 0);
}

TEST_CASE("directions: a step in x and y is the direction of the eight, none for no step")
{
    CHECK(direction_of(1, 1) == DX_RIGHTDOWN);
    CHECK(direction_of(3, 0) == DX_RIGHT);
    CHECK(direction_of(2, -9) == DX_RIGHTUP);
    CHECK(direction_of(0, 4) == DX_DOWN);
    CHECK(direction_of(0, -4) == DX_UP);
    CHECK(direction_of(-1, 5) == DX_LEFTDOWN);
    CHECK(direction_of(-7, 0) == DX_LEFT);
    CHECK(direction_of(-2, -2) == DX_LEFTUP);
    CHECK(direction_of(0, 0) == -1);
}

TEST_CASE("directions: how many eighths of a turn from one way to another, the short way round")
{
    const int ring[8] = {DX_UP, DX_RIGHTUP, DX_RIGHT, DX_RIGHTDOWN, DX_DOWN, DX_LEFTDOWN, DX_LEFT, DX_LEFTUP};

    for (int a = 0; a < 8; a++) {
        for (int b = 0; b < 8; b++) {
            const int d = abs(a - b);

            INFO("from ", ring[a], " to ", ring[b]);
            CHECK(turns_between(ring[a], ring[b]) == (d > 4 ? 8 - d : d));
        }
    }
}

/* ---- riddlers, potions, shops, spell rules and the odds and ends ---- */

TEST_CASE("riddlers: a book given to a riddler starts a riddle for the giver, who has three minutes; a second giver is "
          "sent away meanwhile")
{
    BlankWorld w;
    game().knowledge = a_little_knowledge();
    Character npc = caster({}, {.name = "Riddler"});
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Character b = make_player({.name = "B", .x = ARENA_X + 3});
    Listener ear_a(MAXPLAYER - 1), ear_b(MAXPLAYER - 2);

    ear_a.attach(a.nr());
    ear_b.attach(b.nr());
    define_item_template(FIXTURE_ITEM_TEMPLATE, {.name = "book"});
    npc->npc.want_item = FIXTURE_ITEM_TEMPLATE;
    npc->npc.know_area = RIDDLER_FIRST;

    Item first = Item::create(FIXTURE_ITEM_TEMPLATE);

    npc.hand().hold(first);
    first->carried = (unsigned)npc.nr();
    npc_brain(NSP_NONE).on_give(npc.as_npc(), a, first.nr(), 0);
    CHECK(first->used == USE_EMPTY); /* the book is taken */
    CHECK(game().riddles.guesser(npc).nr() == a.nr());
    CHECK(all_told(ear_a).find("Here is a riddle.") != std::string::npos);

    Item second = Item::create(FIXTURE_ITEM_TEMPLATE);

    npc.hand().hold(second);
    second->carried = (unsigned)npc.nr();
    npc_brain(NSP_NONE).on_give(npc.as_npc(), b, second.nr(), 0);
    CHECK(second->used == USE_ACTIVE);
    CHECK(carries(b, second));
    CHECK(all_told(ear_b).find("I'm still riddling A; please come back later!") != std::string::npos);
    CHECK(game().riddles.guesser(npc).nr() == a.nr());
}

TEST_CASE("riddlers: three minutes later the riddler forgets the guesser and says it is too late")
{
    BlankWorld w;
    game().knowledge = a_little_knowledge();
    Character npc = caster({}, {.name = "Riddler"});
    Character a = make_player({.name = "A", .x = ARENA_X + 2});
    Listener ear(MAXPLAYER - 1);

    ear.attach(a.nr());
    npc->npc.know_area = RIDDLER_FIRST + 2;
    game().riddles.pose(npc, a);
    CHECK(a->player.riddler == npc.nr());
    all_told(ear);
    for (int tick = 1; tick < RIDDLE_TIMEOUT; tick++) {
        game().riddles.count_down(npc);
    }
    CHECK(a->player.riddler == npc.nr());
    game().riddles.count_down(npc);
    CHECK(a->player.riddler == 0);
    CHECK_FALSE(game().riddles.guesser(npc));

    /* an NPC with no such area has no riddles to count down */
    Character other = caster({}, {.name = "Other", .x = ARENA_X + 9});

    other->npc.know_area = RIDDLER_FIRST + RIDDLER_COUNT;
    game().riddles.count_down(other);
    other->npc.know_area = RIDDLER_FIRST - 1;
    game().riddles.count_down(other);
    CHECK(a->player.riddler == 0);
}

TEST_CASE("helping a friend: one who has no mana or a weaker skill than the NPC cannot cast the spells himself, so the "
          "NPC does")
{
    struct Row {
        const char *what;
        int friend_mana_thousandths; /* -1: full */
        int friend_skill;
        bool npc_casts;
    };
    const Row rows[] = {
            {"friend has mana and the same skill", -1, 30, false},
            {"friend has no mana", 0, 30, true},
            {"the NPC's skill is the better", -1, 10, true},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Character buddy = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.name = "Buddy", .mana = 400, .x = ARENA_X + 4});
        Character c = caster({SK_PROTECT, SK_ENHANCE, SK_BLESS}, {.mana = 100});

        INFO(std::string(r.what));
        for (int sk : {SK_PROTECT, SK_ENHANCE, SK_BLESS}) {
            buddy->skill[sk][ST_BARE] = (unsigned char)r.friend_skill;
        }
        buddy.recompute();
        if (r.friend_mana_thousandths >= 0) {
            buddy->a_mana = r.friend_mana_thousandths;
        }
        c->npc_state.friend_hurt = (unsigned short)buddy.nr();
        c->a_mana = 30000;
        CHECK(high(c) == r.npc_casts);
    }
}

TEST_CASE("fighting with potions: an NPC with a greenling or ratling essence drinks it, once, while it fights")
{
    BlankWorld w;
    Character c = caster({}, {.name = "Drinker"});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});
    Listener ear(MAXPLAYER - 1);

    ear.attach(foe.nr());
    define_item_template(IT_GREENLINGESSENCE, {.name = "green essence", .flags = IF_TAKE | IF_USE});
    define_item_template(IT_RATLINGESSENCE, {.name = "rat essence", .flags = IF_TAKE | IF_USE});
    ItemTemplate(IT_GREENLINGESSENCE)->flags |= IF_USEDESTROY;
    Item green = Item::create(IT_GREENLINGESSENCE), rat = Item::create(IT_RATLINGESSENCE);

    c->item[5] = (unsigned)green.nr();
    green->carried = (unsigned)c.nr();
    c->attack_cn = (unsigned short)foe.nr();
    CHECK(high(c));
    CHECK(all_told(ear).find("The Drinker uses a green essence.") != std::string::npos);
    CHECK(green->used == USE_EMPTY); /* and it is drunk */
    CHECK(c->item[5] == 0u);

    /* the same effect already on it: it does not drink another */
    c->item[5] = 0;
    c->item[6] = (unsigned)rat.nr();
    rat->carried = (unsigned)c.nr();
    spell_on(c, IT_RATLINGEYE);
    CHECK_FALSE(high(c));

    /* no effect and a ratling essence: drunk */
    c->spell[0] = 0;
    CHECK(high(c));
    CHECK(all_told(ear).find("The Drinker uses a rat essence.") != std::string::npos);
}

TEST_CASE("Shiva: a relit candle's light is put back to its off value")
{
    BlankWorld w;
    shiva_summons_defined();
    Character c = shiva();
    Item candle = make_item({.name = "candle", .flags = 0, .x = candle_tiles[2][0], .y = candle_tiles[2][1]});

    candle->light[0] = 3;
    candle->light[1] = 12;
    candle->active = 1;
    game().map.add_light(candle_tiles[2][0], candle_tiles[2][1], 12);
    globals()->mdtime = 100;
    globals()->mdday = 40;
    c->npc_state.candle_day = 0;
    low(c);
    CHECK(candle->active == 0);
    CHECK(Tile::at(candle_tiles[2][0], candle_tiles[2][1])->light == 3);
}

TEST_CASE("patrols: after the last of the nine places the patrol starts over from the first")
{
    BlankWorld w;
    Character c = caster({});

    for (int k = 0; k < 9; k++) {
        c->npc.patrol_stops[k] = (ARENA_Y + 10) * MAPX + ARENA_X + 10 + k;
    }
    game().map.remove(c);
    REQUIRE(c.place_at(ARENA_X + 18, ARENA_Y + 10));
    c->npc_state.next_stop = 8;
    low(c);
    CHECK(c->npc_state.next_stop == 0);
}

TEST_CASE("seeing a fight: a master or a group that is attacked by a fighter gives a friend to help when none is set")
{
    Fight f;

    f.watcher->npc.help_group = 4;
    f.see_attack();
    CHECK(f.watcher->npc_state.friend_hurt == f.attacker.nr());
}

TEST_CASE("seeing a fight: the watcher goes on to look at the victim when the attacker is not its business")
{
    Fight f;

    f.watcher->npc.attack_groups[0] = 5; /* attacks all but group 5, the victim's */
    f.attacker->any.group = 5;
    f.victim->any.group = 40;
    CHECK(f.see_attack() == 1);
    CHECK(is_enemy(f.watcher, f.victim));
}

TEST_CASE("spells: casting is refused when the NPC is exhausted by a blast, whatever it wants to cast")
{
    BlankWorld w;
    Character c = caster({SK_HEAL, SK_BLAST});

    c->a_hp = 1000;
    spell_on(c, SK_BLAST);
    CHECK_FALSE(high(c));
}

TEST_CASE("spells: a target that is not in use or is a body is not a target; a blast or a curse or a stun must have a "
          "chance")
{
    BlankWorld w;
    Character c = caster({SK_BLAST, SK_CURSE, SK_STUN}, {.mana = 100});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    foe->flags |= CF_BODY;
    CHECK_FALSE(c.as_npc().try_spell(foe, SK_BLAST));
    foe->flags &= ~CF_BODY;
    foe->used = USE_NONACTIVE;
    CHECK_FALSE(c.as_npc().try_spell(foe, SK_BLAST));
    foe->used = USE_ACTIVE;
    foe->armor = 1000;
    CHECK_FALSE(c.as_npc().try_spell(foe, SK_BLAST));
    foe->armor = 0;
    foe->skill[SK_RESIST][ST_TOTAL] = 250;
    CHECK_FALSE(c.as_npc().try_spell(foe, SK_CURSE));
    CHECK_FALSE(c.as_npc().try_spell(foe, SK_STUN));
    foe->skill[SK_RESIST][ST_TOTAL] = 1;
    CHECK(c.as_npc().try_spell(foe, SK_STUN));
}

TEST_CASE("enemies: a group one monster does not attack a ghost companion unless it has to; and a much stronger foe is "
          "not taken on")
{
    BlankWorld w;
    Character c = caster({});
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    c->any.group = 1;
    foe->any.group = 65536 + 2;
    CHECK(c.as_npc().make_enemy(foe, 0) == 0);
    CHECK(c.as_npc().make_enemy(foe, 1) != 0);
    Character strong = make_player({.name = "Strong", .x = ARENA_X + 5});

    strong->any.group = 8;
    strong->points_tot = 1000000;
    c->points_tot = 0;
    CHECK(c.as_npc().make_enemy(strong, 0) == 0);
}

/* ---- shop restocking ---- */

namespace {

const int WARE_TEMPLATE = FIXTURE_ITEM_TEMPLATE - 1;

/* a shopkeeper whose pack is full of items that are not for sale */
Character full_shopkeeper(int *last_slot)
{
    Character c = caster({}, {.name = "Shopkeeper"});

    c->npc.sale[0] = WARE_TEMPLATE;
    for (int n = 0; n < MAXINV; n++) {
        c->item[n] = 0;
    }
    for (int n = 0; n < MAXINV; n++) {
        Item it = carry_item(c, Carried::pack, n,
                             {.name = "junk", .flags = IF_TAKE | IF_DONATE, .value = (unsigned)(10 + n)});

        (void)it;
    }
    *last_slot = MAXINV - 1;
    return c;
}

int count_ware(Character c)
{
    int n = 0;

    for (auto [slot, it] : c.inventory()) {
        if (it->temp == WARE_TEMPLATE) {
            n++;
        }
    }
    return n;
}

} // namespace

TEST_CASE("restocking: a shopkeeper with room makes the goods he lacks and does not duplicate those he has")
{
    BlankWorld w;
    Character c = caster({}, {.name = "Shopkeeper"});

    define_item_template(WARE_TEMPLATE, {.name = "ware", .flags = IF_TAKE});
    c->npc.sale[0] = WARE_TEMPLATE;
    c.as_npc().restock_shop();
    CHECK(count_ware(c) == 1);
    c.as_npc().restock_shop();
    CHECK(count_ware(c) == 1);
}

TEST_CASE("restocking: with a full pack one unsold item is thrown out, donated or destroyed, so the goods fit")
{
    int outcomes = 0; /* bit 0: some round destroyed it, bit 1: some round donated it */

    for (int round = 0; round < 16 && outcomes != 3; round++) {
        BlankWorld w;
        int last;
        define_item_template(WARE_TEMPLATE, {.name = "ware", .flags = IF_TAKE});
        Character c = full_shopkeeper(&last);
        std::vector<int> junk;

        for (auto [slot, it] : c.inventory()) {
            junk.push_back(it.nr());
        }
        for (int n = 0; n < round; n++) {
            (void)RANDOM(2); /* another roll of the dice for each round */
        }
        c.as_npc().restock_shop();
        CHECK(count_ware(c) == 1);
        for (int in : junk) {
            if (Item(in)->used == USE_EMPTY) {
                outcomes |= 1;
            } else if (Tile::at(497, 512)->it == (unsigned)in || Tile::at(560, 542)->it == (unsigned)in) {
                outcomes |= 2;
            }
        }
    }
    CHECK(outcomes == 3);
}

TEST_CASE("restocking: damaged goods and shop-destroy goods are junked, the rest are repaired")
{
    BlankWorld w;
    Character c = caster({}, {.name = "Shopkeeper"});
    Item bad = carry_item(c, Carried::pack, 3, {.name = "broken", .flags = IF_TAKE});
    Item doomed = carry_item(c, Carried::pack, 4, {.name = "doomed", .flags = IF_TAKE | IF_SHOPDESTROY});
    Item good = carry_item(c, Carried::pack, 5, {.name = "worn", .flags = IF_TAKE});

    bad->damage_state = 2;
    good->current_damage = 500;
    c.as_npc().restock_shop();
    CHECK(bad->used == USE_EMPTY);
    CHECK(doomed->used == USE_EMPTY);
    CHECK(c->item[3] == 0);
    CHECK(c->item[4] == 0);
    CHECK(good->used == USE_ACTIVE);
    CHECK(good->current_damage == 0);
}

TEST_CASE("donating: an item given up with a bad place number goes to one of the two donation tiles")
{
    BlankWorld w;
    Item it = make_item({.name = "gift", .flags = IF_TAKE | IF_DONATE, .x = ARENA_X, .y = ARENA_Y});

    god_donate_item(it, 0);
    int at_first = Tile::at(497, 512)->it == (unsigned)it.nr();
    int at_second = Tile::at(560, 542)->it == (unsigned)it.nr();

    CHECK((at_first + at_second) == 1);
}

/* ---- edges the cases above leave open ---- */

TEST_CASE("dropping, attacking and giving: only from the four tiles beside the spot, whichever way one faces")
{
    BlankWorld w;
    Character c = walker(ARENA_X + 10);
    Character foe = make_player({.name = "Foe", .x = ARENA_X, .y = ARENA_Y});

    carry_item(c, Carried::hand);
    for (int dx = -2; dx <= 2; dx++) {
        for (int dy = -2; dy <= 2; dy++) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            const bool beside = abs(dx) + abs(dy) == 1;

            INFO("from ", dx, ",", dy);
            for (int act : {ACT_DROP, ACT_ATTACK, ACT_GIVE}) {
                int acted = 0;

                for (int dir : {DX_LEFT, DX_RIGHT, DX_UP, DX_DOWN}) {
                    game().map.remove(c);
                    REQUIRE(c.place_at(ARENA_X + dx, ARENA_Y + dy));
                    c->status = 0;
                    c->status2 = 99; /* no action */
                    c->cerrno = ERR_NONE;
                    c->dir = (unsigned char)dir;
                    if (act == ACT_DROP) {
                        c.go_drop(ARENA_X, ARENA_Y);
                    } else if (act == ACT_ATTACK) {
                        acted += c.go_attack(foe) == 1; /* (which of the attack's pictures is shown is random) */
                        continue;
                    } else {
                        c.go_give(foe);
                    }
                    acted += started_action(c) == act;
                }
                INFO("action ", act);
                CHECK(acted == (beside ? 1 : 0)); /* and facing it */
            }
        }
    }
}

TEST_CASE("following: nobody is followed to within five tiles of the map's edge")
{
    BlankWorld w;
    Character c = walker(20, 20);
    Character leader = make_player({.name = "Leader", .x = 22, .y = 20});
    struct Row {
        int x, y, near_x, near_y;
        bool follows;
    };
    const int right = MAPX - 6, low = MAPY - 6;
    const Row rows[] = {{5, 100, 9, 100, true},
                        {4, 100, 9, 100, false},
                        {right, 100, right - 4, 100, true},
                        {right + 1, 100, right - 4, 100, false},
                        {100, 5, 100, 9, true},
                        {100, 4, 100, 9, false},
                        {100, low, 100, low - 4, true},
                        {100, low + 1, 100, low - 4, false}};

    for (const Row &r : rows) {
        INFO("leader at ", r.x, ",", r.y);
        game().map.remove(leader);
        game().map.remove(c);
        REQUIRE(leader.place_at(r.x, r.y));
        REQUIRE(c.place_at(r.near_x, r.near_y));
        CHECK((c.follow_step(leader) != 0) == r.follows);
    }
}

TEST_CASE("following: a player's own step suspends it for fifteen seconds")
{
    BlankWorld w;
    Character pl = make_player({.name = "Pl"});
    Character leader = make_player({.name = "Leader", .x = ARENA_X + 6});

    pl->any.following = leader.nr();
    pl->any.follow_suspend = 1000;
    globals()->ticker = 1000 + seconds(15) - 1;
    pl.follow_orders();
    CHECK_FALSE(pl.is_walking());
    globals()->ticker = 1000 + seconds(15);
    pl.follow_orders();
    CHECK(pl.is_walking());
}

TEST_CASE("making an enemy: one of more than twenty-five times its experience and 500 is left alone unless he attacked")
{
    BlankWorld w;
    Character c = walker();
    Character foe = make_player({.name = "Foe", .x = ARENA_X + 3});

    c->any.group = 5;
    c->points_tot = 100;
    foe->points_tot = 600 * 25 + 1;
    CHECK(c.as_npc().make_enemy(foe, 0) == 0);
    foe->points_tot = 600 * 25;
    CHECK(c.as_npc().make_enemy(foe, 0) != 0);
}

TEST_CASE("making an enemy: whom it already fights it leaves only for one as near who attacks it while the other does "
          "not, or for a nearer one when #closeenemy is on")
{
    struct Row {
        const char *what;
        int distance; /* of the new enemy; the old one is four tiles off */
        bool close_enemy, old_attacks, new_attacks, changes;
    };
    const Row rows[] = {{"nearer", 2, false, false, false, false},
                        {"nearer, close enemy", 2, true, true, false, true},
                        {"farther, close enemy", 6, true, false, true, false},
                        {"as near, attacking", 4, false, false, true, true},
                        {"as near, both attacking", 4, false, true, true, false},
                        {"as near, idle", 4, false, false, false, false},
                        {"farther, attacking", 6, false, false, true, false}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = walker();
        Character old_foe = make_player({.name = "Old", .x = ARENA_X + 4});
        Character new_foe = make_player({.name = "New", .x = ARENA_X - r.distance});

        INFO(std::string(r.what));
        c->any.group = 5;
        if (r.close_enemy) {
            globals()->flags |= GF_CLOSEENEMY;
        }
        c->attack_cn = (unsigned short)old_foe.nr();
        old_foe->attack_cn = r.old_attacks ? (unsigned short)c.nr() : 0;
        new_foe->attack_cn = r.new_attacks ? (unsigned short)c.nr() : 0;
        c.as_npc().make_enemy(new_foe, 1);
        CHECK(is_enemy(c, new_foe));
        CHECK(c->attack_cn == (r.changes ? new_foe : old_foe).nr());
    }
}

TEST_CASE("NPC texts: a ghost companion speaks them only at its most talkative, anyone else always")
{
    BlankWorld w;
    Character c = walker();
    Character near_by = make_player({.name = "Pl", .x = ARENA_X + 2});
    Listener ear(MAXPLAYER - 1);
    auto says = [&](int temp, int talkative) {
        c->temp = (unsigned short)temp;
        c->npc.talkative = talkative;
        all_told(ear);
        char rat[] = "Rat";
        c.as_npc().say_text(SAY_KILL, rat);
        return has(all_told(ear), "So long, Rat!");
    };

    define_char_template(CT_COMPANION, {.name = "Ghost"});
    ear.attach(near_by.nr());
    copy_text(c->npc.say_kill, "So long, %s!");
    CHECK(says(CT_COMPANION, -10));
    CHECK_FALSE(says(CT_COMPANION, -9));
    CHECK_FALSE(says(CT_COMPANION, -11));
    CHECK_FALSE(says(CT_COMPANION, 0));
    CHECK(says(0, 0));
}

TEST_CASE("a rare weapon is what a unique template that is held as a weapon makes, until it is changed")
{
    BlankWorld w;
    constexpr int THING = 150;
    Item it = make_item({.name = "thing"});
    const struct {
        const char *what;
        unsigned long long flags;
        unsigned short placement;
        bool rare;
    } rows[] = {{"a unique sword", IF_UNIQUE | IF_WP_SWORD, PL_WEAPON, true},
                {"a sword", IF_WP_SWORD, PL_WEAPON, false},
                {"a unique cap", IF_UNIQUE, PL_HEAD, false}};

    it->temp = THING;
    for (const auto &r : rows) {
        INFO(r.what);
        define_item_template(THING, {.name = "thing", .flags = r.flags, .placement = r.placement});
        CHECK(it.is_rare_weapon() == r.rare);
    }
    define_item_template(THING, {.name = "thing", .flags = IF_UNIQUE, .placement = PL_WEAPON});
    CHECK(it.is_rare_weapon());
    it->temp = 0; /* (a soulstone's work) */
    CHECK_FALSE(it.is_rare_weapon());
}

TEST_CASE("unique items: those in the hand, the pack, worn and in every place of the depot are counted")
{
    BlankWorld w;
    Character pl = make_player({.name = "Pl"});
    for (int temp = 280; temp < 284; temp++) {
        define_rare_weapon(temp);
    }
    auto give = [&](Carried where, int slot, int temp) {
        Item it = carry_item(pl, where, slot);

        it->temp = (unsigned short)temp;
        return it;
    };

    give(Carried::hand, 0, 100);
    give(Carried::pack, 0, 100);
    CHECK(pl.count_uniques() == 0);
    give(Carried::hand, 0, 280);
    CHECK(pl.count_uniques() == 1);
    give(Carried::pack, MAXINV - 1, 281);
    CHECK(pl.count_uniques() == 2);
    give(Carried::worn, WN_RHAND, 282);
    CHECK(pl.count_uniques() == 3);
    for (int slot : {0, MAXDEPOT - 1}) {
        Item it = give(Carried::pack, 1, 283);

        pl->item[1] = 0;
        pl->depot[slot] = (unsigned)it.nr();
    }
    CHECK(pl.count_uniques() == 5);
}

TEST_CASE("spells: one still on the target is cast again from the half of its time on, and the mark on the target goes "
          "after eight ticks")
{
    BlankWorld w;
    Character c = caster({SK_BLESS}, {.mana = 200});
    Character target = make_npc({.name = "Target", .x = ARENA_X + 2});

    spell_on(target, SK_BLESS);
    Item((int)target->spell[0])->active = 501;
    CHECK(c.as_npc().try_spell(target, SK_BLESS) == 0);
    Item((int)target->spell[0])->active = 500;
    CHECK(c.as_npc().try_spell(target, SK_BLESS) == 1);
    CHECK((unsigned)target->any.queued_spells == SP_BLESS);
    int ticks = 0;

    while (target->any.queued_spells && ticks < 50) {
        game().effect_ticker.tick();
        ticks++;
    }
    CHECK(ticks == 8);
}

TEST_CASE("a ghost companion that goes takes its gold and its things with it")
{
    BlankWorld w;
    define_char_template(CT_COMPANION, {.name = "Ghost"});
    Character c = walker();
    Item thing = carry_item(c, Carried::pack, 3);

    c->temp = CT_COMPANION;
    c->gold = 500;
    c.as_npc().die_as_companion();
    CHECK(thing->used == USE_EMPTY);
    for (Character body : Character::all()) {
        CHECK(body->gold == 0);
    }
}
