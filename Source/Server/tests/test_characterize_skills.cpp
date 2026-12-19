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
 * Characterisation test for using skills and spells (skill_driver.cpp):
 * every skill number used by players and NPCs on themselves, on another
 * player, on an NPC near or out of sight, with no target, with skill
 * levels, mana, endurance, luck, kindred, moon, immunity and sense made
 * up, existing spells and exhaustion on them, an item in the hand to
 * identify or repair, no magic; and the spells' effects cast directly
 * with a power, as scrolls do; and the log lines (chlog, xlog) they
 * wrote. Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "core/server.h"
#include "game/skills/ability.h"
#include "game/skills/spell.h"
#include "game/skills/skill.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"
#include "game/skills/skill_driver.h"
#include "game/skills/spell_steps.h"

namespace {

void lift(int cn)
{
    for (int m : {world.chars[cn].x + world.chars[cn].y * MAPX, world.chars[cn].tox + world.chars[cn].toy * MAPX}) {
        if (m >= 0 && m < MAPX * MAPY) {
            if (world.map[m].ch == (unsigned)cn) {
                world.map[m].ch = 0;
            }
            if (world.map[m].to_ch == (unsigned)cn) {
                world.map[m].to_ch = 0;
            }
        }
    }
}

const int spell_temps[] = {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_CURSE,  SK_STUN,
                           SK_HEAL,  SK_MSHIELD, SK_BLAST,   SK_WIMPY, SK_RECALL, SK_GHOST};

const int usable[] = {SK_LIGHT,  SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_CURSE, SK_IDENT, SK_BLAST,   SK_REPAIR,
                      SK_RECALL, SK_STUN,    SK_DISPEL,  SK_WIMPY, SK_HEAL,  SK_GHOST, SK_MSHIELD, SK_WARCRY};

const int casts[] = {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_MSHIELD, SK_HEAL, SK_CURSE, SK_STUN};

} // namespace

TEST_CASE("characterize: using skills and spells")
{
    OpenWorld w;
    srandom(3);
    game().item_pool.init();
    ensure_see_map();

    const int litan = 1344, dorun = 1;
    std::vector<int> npcs = chars_where(is_npc, 200);
    REQUIRE(npcs.size() >= 10);
    const int cast[] = {litan, dorun, npcs[3], npcs[7]};
    const int far_npc = npcs[9];
    const int pool[] = {litan, dorun, npcs[3], npcs[7], far_npc};

    int m0 = 0; /* a free tile well inside the map: the area around it is lit */
    for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    int x0 = m0 % MAPX, y0 = m0 / MAPX;
    for (int y = y0 - 12; y <= y0 + 12; y++) { /* light enough to see the targets */
        for (int x = x0 - 12; x <= x0 + 12; x++) {
            world.map[x + y * MAPX].light = 200;
        }
    }

    std::vector<struct character> saved;
    for (int cn : pool) {
        saved.push_back(world.chars[cn]);
    }
    std::vector<unsigned char> used_before(MAXCHARS);
    for (int cn = 0; cn < MAXCHARS; cn++) {
        used_before[cn] = world.chars[cn].used;
    }

    Listener ear_litan(MAXPLAYER - 1), ear_dorun(MAXPLAYER - 2);
    ear_litan.attach(litan);
    ear_dorun.attach(dorun);
    saved[0].connection = world.chars[litan].connection;
    saved[1].connection = world.chars[dorun].connection;

    LogTo log("skills.log");
    Rng r(99);
    Digest d;
    int slot = STATS_ITEM1 + 200;

    for (int round = 0; round < 8000; round++) {
        for (int cn : pool) {
            lift(cn);
        }
        for (size_t k = 0; k < std::size(pool); k++) {
            world.chars[pool[k]] = saved[k];
        }
        for (int n = 1; n < MAXEFFECT; n++) {
            world.effects[n].used = USE_EMPTY;
        }
        world.globals->newmoon = r.next(5) == 0;
        world.globals->fullmoon = !world.globals->newmoon && r.next(5) == 0;

        int cn = cast[r.next(4)];
        stand(cn, x0, y0);
        int co;
        switch (r.next(6)) {
        case 0:
            co = cn;
            break;
        case 1:
            co = cn == litan ? dorun : litan;
            break;
        case 2:
            co = npcs[3] == cn ? npcs[7] : npcs[3];
            break;
        case 3:
            co = far_npc;
            break;
        default:
            co = 0;
            break;
        }
        for (int other : pool) {
            if (other != cn && other != far_npc) {
                stand(other, x0 + 1, y0 + 1);
            }
        }
        if (r.next(3) == 0) { /* at the edge of a warcry's reach */
            static const int edge[] = {-11, -10, -9, 8, 9, 10};
            lift(far_npc);
            int fx = x0 + edge[r.next(6)], fy = y0 + edge[r.next(6)];
            if (!world.map[fx + fy * MAPX].ch && !(world.map[fx + fy * MAPX].flags & MF_MOVEBLOCK)) {
                world.chars[far_npc].x = world.chars[far_npc].tox = fx;
                world.chars[far_npc].y = world.chars[far_npc].toy = fy;
                world.chars[far_npc].used = USE_ACTIVE;
                world.map[fx + fy * MAPX].ch = far_npc;
            } else {
                stand(far_npc, x0 + 40, y0 + 30);
            }
        } else {
            stand(far_npc, x0 + 40, y0 + 30);
        }

        for (int who : {cn, co}) {
            if (!who) {
                continue;
            }
            struct character &ch = world.chars[who];
            for (int z = 0; z < 50; z++) {
                if (r.next(3) == 0) {
                    ch.skill[z][0] = r.next(4) ? r.range(1, 100) : 0;
                    ch.skill[z][ST_TOTAL] = r.range(0, 150);
                }
            }
            bool weak = r.next(6) == 0; /* below a buff's power: the spell is weakened */
            for (int z = 0; z < 5; z++) {
                ch.attrib[z][0] = weak ? r.range(1, 20) : r.range(10, 120);
            }
            ch.a_mana = r.range(0, 120) * 1000;
            ch.a_end = r.range(0, 200) * 1000;
            ch.a_hp = r.range(1, 300) * 1000;
            if (r.next(3) == 0) { /* bad luck, also just past a multiple of 500 (where /500 and /501 differ) */
                ch.luck = r.next(2) ? -r.range(0, 12000) : -(500 * r.range(1, 24) + r.range(0, 30));
            } else {
                ch.luck = r.next(3) == 0 ? 0 : r.range(1, 100);
            }
            ch.kindred = 1 << r.next(16);
            if (r.next(4) == 0) {
                ch.skill[SK_RESIST][ST_TOTAL] = r.range(0, 1);
            } else if (r.next(4) == 0) {
                ch.skill[SK_RESIST][ST_TOTAL] = r.range(150, 255);
            }
            if (r.next(5) == 0) {
                ch.alignment = 10000;
            }
            bool full = r.next(who != cn ? 6 : 10) == 0; /* all 20 spell slots taken */
            if (r.next(12) == 0) {
                ch.flags |= CF_NOMAGIC;
            }
            if (r.next(8) == 0) {
                ch.npc_state.master = cn;
            }
            for (int n = 0; n < 20; n++) {
                if (full || r.next(who == cn ? 10 : 4) == 0) {
                    int in = slot + (who == cn ? 0 : 20) + n;
                    craft_item(in, r, spell_temps[r.next((int)std::size(spell_temps))], IF_SPELL);
                    world.items[in].power = r.range(0, 200);
                    world.items[in].active = r.range(1, TICKS * 120);
                    world.items[in].carried = who;
                    ch.spell[n] = in;
                } else {
                    ch.spell[n] = 0;
                }
            }
        }
        struct character &me = world.chars[cn];
        me.skill_target1 = co;
        me.attack_cn = r.next(3) == 0 ? (co ? co : far_npc) : 0;
        int held = slot + 60;
        if (r.next(2)) {
            craft_item(held, r, 1, r.next(4) == 0 ? IF_NOREPAIR : 0);
            world.items[held].damage_state = r.range(0, 3);
            world.items[held].power = r.next(4) == 0 ? 0 : r.range(0, 120);
            world.items[held].carried = cn;
            if (r.next(2)) { /* wear it can show (a failed repair damages it further) */
                world.items[held].max_damage = r.range(1, 3000000);
                world.items[held].current_damage = r.range(0, 1000000);
            }
            me.citem = held;
        } else {
            me.citem = 0;
        }

        static const int rare[] = {SK_WARCRY, SK_REPAIR, SK_GHOST};
        int pick = r.next(5);
        int nr = pick == 0   ? r.next(50)
                 : pick == 1 ? rare[r.next(3)]
                 : pick == 2 ? casts[r.next((int)std::size(casts))]
                             : usable[r.next((int)std::size(usable))];
        if (nr == SK_WARCRY && r.next(4)) {
            me.a_end = r.range(150, 300) * 1000;
        }
        for (int other : pool) { /* good NPCs and resistance around (warcry) */
            if (other != cn && is_npc(other)) {
                world.chars[other].alignment = r.next(3) == 0 ? 10000 : 0;
                world.chars[other].skill[SK_RESIST][ST_TOTAL] = r.next(3) == 0 ? r.range(150, 255) : r.range(0, 40);
                if (r.next(5) == 0) {
                    world.chars[other].flags |= CF_IMMORTAL;
                }
                if (r.next(5) == 0) {                  /* grouped with the caster */
                    const int member = r.range(1, 10); /* 10: just past the group slots */
                    (member < 10 ? me.player.group_members[member - 1] : me.any.following) = other;
                }
            }
        }
        if (r.next(8)) {
            me.skill[nr][0] = r.range(1, 100);
            me.skill[nr][ST_TOTAL] = r.next(4) == 0 ? r.range(0, 20) : r.range(20, 250);
        }
        if (r.next(3)) {
            me.a_mana = r.range(20, 200) * 1000;
        }
        if (r.next(4) == 0) { /* concentration: cheaper spells, down to 1 */
            me.skill[SK_CONCEN][0] = 1;
            me.skill[SK_CONCEN][ST_TOTAL] = r.range(100, 600);
        }
        bool direct = co && r.next(5) == 0; /* the spell's effect alone, as scrolls cast it */
        int direct_nr = casts[r.next((int)std::size(casts))], direct_power = r.range(0, 200);
        if (co && co != cn && r.next(2) == 0) {
            /* sensing the caster: at the edges of the level + 5 (a failed cast) and of the
               power - 10 (a cast; no race or moon change to the power then) */
            int base = direct ? direct_power : me.skill[nr][ST_TOTAL];
            int sense = r.next(2) ? base + r.range(5, 6) : base - r.range(9, 11);
            if (r.next(2)) {
                me.kindred = KIN_HARAKIM;
                world.globals->newmoon = world.globals->fullmoon = 0;
                world.chars[co].skill[SK_IMMUN][ST_TOTAL] = 0;
            }
            world.chars[co].skill[SK_SENSE][ST_TOTAL] = (unsigned char)max(0, min(255, sense));
        }
        if (co && r.next(3) == 0) { /* someone at co's or the caster's side who fights the caster */
            int side = co == npcs[7] || cn == npcs[7] ? npcs[3] : npcs[7];
            static const int offs[] = {1, -1, MAPX, -MAPX};
            int by = r.next(2) ? co : cn;
            int sm = world.chars[by].x + world.chars[by].y * MAPX + offs[r.next(4)];
            if (side != cn && side != co && !world.map[sm].ch && !(world.map[sm].flags & MF_MOVEBLOCK)) {
                lift(side);
                world.chars[side].x = world.chars[side].tox = sm % MAPX;
                world.chars[side].y = world.chars[side].toy = sm / MAPX;
                world.map[sm].ch = side;
                world.chars[side].attack_cn = cn;
                if (r.next(2)) { /* its Resist close to the caster's level (the roll to cast on it too) */
                    world.chars[side].skill[SK_RESIST][ST_TOTAL] =
                            (unsigned char)max(0, min(255, me.skill[nr][ST_TOTAL] + r.range(-3, 3)));
                }
            }
        }
        if (r.next(6) == 0) {
            set_old_slot(me, 'a', 71, MAXSAY - r.range(0, 2 * CNTSAY));
        } else if (nr == SK_LIGHT && r.next(2)) { /* at the flood limit */
            set_old_slot(me, 'a', 71, MAXSAY - CNTSAY + r.range(-1, 1));
        }
        if (co && co != cn && r.next(6) == 0) { /* immunity at the power: the spell keeps 1 */
            int base = direct ? direct_power : me.skill[nr][ST_TOTAL];
            world.chars[co].skill[SK_IMMUN][ST_TOTAL] = (unsigned char)max(0, min(255, 2 * base + r.range(-1, 1)));
        }
        if (direct) {
            d.add(spell(direct_nr)->cast(Character(cn), Character(co), direct_power));
        } else {
            Character(cn).use_skill(nr);
        }

        d.add(round);
        for (int who : pool) {
            fold_char(d, who);
            for (int n = 0; n < 20; n++) {
                if (int in = world.chars[who].spell[n]) {
                    fold_bytes(d, &world.items[in], sizeof(world.items[in]));
                }
            }
        }
        if (me.citem) {
            fold_bytes(d, &world.items[me.citem], sizeof(world.items[me.citem]));
        }
        for (int n = 1; n < MAXEFFECT; n++) {
            if (world.effects[n].used) {
                fold_bytes(d, &world.effects[n], sizeof(world.effects[n]));
            }
        }
        /* characters the skill made (a ghost companion, a body): fold, then remove */
        for (int c2 = 1; c2 < MAXCHARS; c2++) {
            if (world.chars[c2].used != used_before[c2]) {
                d.add(c2);
                fold_char(d, c2);
                lift(c2);
                world.chars[c2].used = used_before[c2];
            }
        }
        ear_litan.fold(d);
        ear_dorun.fold(d);
    }

    fold_log(d, log.file);

    MESSAGE("skills digest ", d.h);
    /* re-recorded for the warcry changes: 10 tiles right and down too (it
       stopped at 9), the warcrier not counted as a miss, its spell items
       named "Warcry Stun" and "Warcry Fear" */
    CHECK(d.h == 14021772925652612855ULL);
}

TEST_CASE("skills: Protect with the skill but a total of 0 is cast like the other buffs")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();

    const int dorun = 1;
    int m0 = 0; /* a free tile well inside the map */
    for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    stand(dorun, m0 % MAPX, m0 / MAPX);
    world.map[world.chars[dorun].x + world.chars[dorun].y * MAPX].light = 200;

    struct character &ch = world.chars[dorun];
    for (int n = 0; n < 20; n++) {
        ch.spell[n] = 0;
    }
    ch.flags &= ~CF_NOMAGIC;
    ch.skill_target1 = 0;
    ch.skill[SK_PROTECT][0] = 1; /* has it, but the total isn't computed yet */
    ch.skill[SK_PROTECT][ST_TOTAL] = 0;
    ch.skill[SK_CONCEN][0] = 0;
    ch.a_mana = 100 * 1000;

    Character(dorun).use_skill(SK_PROTECT);

    CHECK(v(ch.a_mana) == 85 * 1000); /* it was cast: 15 mana, whether focus held or not */
}

TEST_CASE("skills: Repair with endurance below 0 is too exhausted")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();

    const int dorun = 1;
    struct character &ch = world.chars[dorun];
    Rng r(1);
    int held = STATS_ITEM1 + 260;
    craft_item(held, r, 1, 0);
    world.items[held].damage_state = 1;
    world.items[held].power = 10;
    world.items[held].carried = dorun;
    ch.citem = held;
    ch.skill[SK_REPAIR][0] = 1;
    ch.skill[SK_REPAIR][ST_TOTAL] = 100;
    ch.a_end = -5000; /* endurance can go below 0 (hits, running) */

    Character(dorun).use_skill(SK_REPAIR);

    CHECK(v(ch.a_end) == -5000);
    CHECK(v(ch.citem) == (unsigned)held);
    CHECK(v(world.items[held].damage_state) == 1);
}

/* the focus rolls, immunity and repair at their edges, called directly: the
   random rounds above reach them too rarely to pin every boundary (luck where
   /500 rounds differently, a chance of exactly 0 or 18, an item as hard as the
   skill, how far a failed repair misses) */
TEST_CASE("characterize: the focus rolls, immunity and repair at their edges")
{
    OpenWorld w;
    srandom(11);
    game().item_pool.init();

    const int dorun = 1;
    std::vector<int> npcs = chars_where(is_npc, 10);
    REQUIRE(npcs.size() >= 4);
    const int npc = npcs[3];
    Listener ear(MAXPLAYER - 1);
    ear.attach(dorun);

    std::vector<int> lucks = {0, 1, 100, -1, -499, -500, -501, -999, -1000, -12000};
    for (int k = 1; k <= 25; k++) {
        for (int j : {0, 1, k - 1, k, k + 1, 30}) {
            lucks.push_back(-(500 * k + j));
        }
    }

    Digest d;
    for (int who : {dorun, npc}) {
        Character c(who);
        int saved = world.chars[who].luck;
        for (int luck : lucks) {
            world.chars[who].luck = luck;
            for (int d20 = 0; d20 <= 20; d20++) {
                for (int round = 0; round < 4; round++) {
                    d.add(chance(c, d20));
                }
            }
            for (int skill : {0, 1, 2, 10, 50, 100, 150, 250}) {
                for (int power : {0, 1, 2, 5, 10, 50, 99, 100, 101, 150, 151, 225, 226, 255}) {
                    for (int d20 : {10, 12, 18}) {
                        d.add(c.chance_base(skill, d20, power));
                    }
                }
            }
        }
        world.chars[who].luck = saved;
    }
    for (int power = 0; power <= 260; power++) {
        for (int immun = 0; immun <= 260; immun += 3) {
            d.add(spell_immunity(power, immun));
        }
    }

    /* repair: an item as hard as the skill or just harder; worn items that a
       failed repair wears further, by how far the roll missed */
    struct character &ch = world.chars[dorun];
    Rng r(5);
    int held = STATS_ITEM1 + 300;
    for (int round = 0; round < 3000; round++) {
        craft_item(held, r, 1, r.next(8) == 0 ? IF_NOREPAIR : 0);
        world.items[held].damage_state = r.range(0, 4);
        world.items[held].carried = dorun;
        world.items[held].max_damage = r.next(4) ? r.range(1, 4000000) : 0;
        world.items[held].current_damage = r.range(0, 2000000);
        int skill = r.range(1, 120);
        ch.skill[SK_REPAIR][0] = 1;
        ch.skill[SK_REPAIR][ST_TOTAL] = skill;
        world.items[held].power = r.next(3) == 0 ? 0 : skill + r.range(-2, 1);
        ch.a_end = r.range(0, 200) * 1000;
        ch.citem = held;
        Character(dorun).use_skill(SK_REPAIR);
        d.add(v(ch.a_end));
        d.add(v(ch.citem) == (unsigned)held);
        if (ch.citem == (unsigned)held || world.items[held].used) {
            fold_bytes(d, &world.items[held], sizeof(world.items[held]));
        }
        if (ch.citem && ch.citem != (unsigned)held) { /* the fresh copy: put it away */
            world.items[ch.citem].used = USE_EMPTY;
        }
        ch.citem = 0;
        ear.fold(d);
    }

    MESSAGE("edges digest ", d.h);
    CHECK(d.h == 2449297836115303960ULL);
}
