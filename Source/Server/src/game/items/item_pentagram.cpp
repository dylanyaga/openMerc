/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* The pentagram quest (enemy spawns, solving, the pentagram tick) and the blood pentagram. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"

static void boost_char(Character cn, int divi)
{
    int n, in, rank, exp;
    char buf[80];

    for (n = 0; n < MAXATTRIB; n++) {
        if (cn->attrib[n][ST_BARE] > divi) {
            cn->attrib[n][ST_BARE] += RANDOM(cn->attrib[n][ST_BARE] / divi);
        }
    }
    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][ST_BARE] > divi) {
            cn->skill[n][ST_BARE] += RANDOM(cn->skill[n][ST_BARE] / divi);
        }
    }

    // name and reference = "Strong <name>", cut to 39 characters, the rest of
    // the 40 bytes zeroed (what strncpy(dst, buf, 39) + dst[39] = 0 did,
    // written so the compiler doesn't warn about the deliberate cut)
    sprintf(buf, "Strong %s", cn->name);
    memset(cn->name, 0, 40);
    memcpy(cn->name, buf, min(strlen(buf), (size_t)39));
    memset(cn->reference, 0, 40);
    memcpy(cn->reference, buf, min(strlen(buf), (size_t)39));

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        exp = cn->points_tot / 10 + RANDOM(cn->points_tot / 20 + 1);
        rank = Ranks::rank_of(exp);

        format_text(Item(in)->name, "Soulstone");
        format_text(Item(in)->reference, "soulstone");
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, exp);

        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(exp);
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

static int spawn_penta_enemy(int in)
{
    int cn, tmp;

    if (PentagramData(Item(in)).level() == 10) {
        tmp = RANDOM(2) + 9;
    } else if (PentagramData(Item(in)).level() == 11) {
        tmp = RANDOM(2) + 11;
    } else if (PentagramData(Item(in)).level() == 17) {
        tmp = RANDOM(2) + 17;
    } else if (PentagramData(Item(in)).level() == 18) {
        tmp = RANDOM(2) + 18;
    } else if (PentagramData(Item(in)).level() == 21) {
        tmp = 22;
    } else if (PentagramData(Item(in)).level() == 22) {
        tmp = 23;
    } else if (PentagramData(Item(in)).level() == 23) {
        tmp = 24;
    } else {
        tmp = RANDOM(3) - 1 + PentagramData(Item(in)).level();
    }

    if (tmp < 0) {
        tmp = 0;
    }

    if (tmp >= 22) {
        tmp -= 22;
        if (tmp > 3) {
            tmp = 3;
        }
        cn = Npc::spawn(CT_PENTATOP1ST + tmp, 0).nr();
    } else if (tmp > 17) {
        tmp -= 17;
        if (tmp > 4) {
            tmp = 4;
        }
        cn = Npc::spawn(CT_PENTAICE1ST + tmp, 0).nr();
    } else {
        cn = Npc::spawn(CT_PENTA1ST + tmp, 0).nr();
    }

    if (!cn) {
        return 0;
    }
    Character(cn)->flags &= ~CF_RESPAWN;
    Character(cn)->data[0] = in;
    Character(cn)->data[NPD_RESTPOS] = XY2M(Item(in)->x, Item(in)->y);
    Character(cn)->data[NPD_RANDWALK] = minutes(2);
    Character(cn)->data[NPD_RANDWALKDIST] = 8;
    Character(cn)->dir = 1;

    if (!RANDOM(25)) {
        boost_char(Character(cn), 5);
    }

    if (!Character(cn).place_near(Item(in)->x, Item(in)->y)) {
        Character(cn).destroy_items();
        Character(cn)->used = USE_EMPTY;
        return 0;
    } else {
        return cn;
    }
}

void PentagramQuest::new_round(int players_online)
{
    needed_ = players_online + RANDOM(20) + RANDOM(20) + RANDOM(20);
    xlog("New solve will be at %d (%d online)", needed_, players_online);
}

static void solved_pentagram(Character cn, int in)
{
    int bonus;

    bonus = (PentagramData(Item(in)).number() * PentagramData(Item(in)).number() * 3) / 7 + 1;
    cn->data[CHD_PENTEXP] += bonus;

    cn.log(0, "You solved the pentagram quest. Congratulations! You will get %d bonus experience points.\n", bonus);
    chlog(cn.nr(), "Solved pentagram quest");

    for (Character co : Character::all()) {
        if (!co.has(CF_PLAYER | CF_USURP)) {
            continue;
        }

        if (co->used == USE_ACTIVE) {
            if (co.nr() != cn.nr()) {
                co.log(0, "%s solved the pentagram quest!\n", cn->name);
            }
        }

        if (co->data[CHD_PENTEXP]) {
            co.give_exp(co->data[CHD_PENTEXP], 0, -1);
            co->data[CHD_PENTEXP] = 0;
        }
    }

    for (Item it : Item::all()) {
        if (it->driver != IDR_PENTAGRAM) {
            continue;
        }
        if (it->active == 0) {
            if (it->light[0] != it->light[1] && it->x > 0) {
                game().map.add_light(it->x, it->y, it->light[1] - it->light[0]);
            }
        }
        it->duration = it->active = TICKS * (10 + RANDOM(20));
    }
    game().pentagrams.new_round(globals()->players_online);
}

int PentagramKind::use(Character c, Item it) const
{
    int n, v, tot = 0, act = 0, b[5] = {0, 0, 0, 0, 0}, bv[5] = {0, 0, 0, 0, 0}, exp = 0, co, m;
    int r1, r2;

    if (it->active) {
        if (c.nr()) {
            c.log(0, "This pentagram is already active.\n");
        } else {
            for (m = 1; m < 4; m++) {
                if ((co = it.data(m)) == 0 || Character(co).data(0) != it.nr() || Character(co)->used == USE_EMPTY ||
                    Character(co).is_body()) {
                    it.set_data(m, spawn_penta_enemy(it.nr()));
                }
            }
        }
        return 0;
    }

    r1 = c.rank();
    r2 = PentagramData(it).level();
    if (r2 < 5) {
        r2 += 5;
    } else if (r2 < 7) {
        r2 += 6;
    } else if (r2 < 9) {
        r2 += 7;
    } else if (r2 < 11) {
        r2 += 8;
    } else {
        r2 += 9;
    }

    if (r1 > r2) {
        c.log(0, "You cannot use this pentagram. It is reserved for rank %s and below.\n",
              rank_name[min(23, max(0, r2))]);
        return 0;
    }

    v = PentagramData(it).number();
    PentagramData(it).set_activator(c.nr());
    it->duration = -1;

    c.log(1, "You activated the pentagram with the value %d. It is worth %d experience point%s.\n", v, (v * v) / 7 + 1,
          v == 1 ? "" : "s");

    for (Item pent : Item::all()) {
        if (pent->driver != IDR_PENTAGRAM) {
            continue;
        }
        tot++;
        if (pent.nr() != it.nr() && pent->active != (unsigned int)-1) {
            continue;
        }
        act++;
        if (PentagramData(pent).activator() != (unsigned int)c.nr()) {
            continue;
        }

        v = PentagramData(pent).number();
        if (v > bv[0]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = bv[0];
            bv[0] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = b[0];
            b[0] = pent.nr();
        } else if (v > bv[1]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = pent.nr();
        } else if (v > bv[2]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = pent.nr();
        } else if (v > bv[3]) {
            bv[4] = bv[3];
            bv[3] = v;
            b[4] = b[3];
            b[3] = pent.nr();
        } else if (v > bv[4]) {
            bv[4] = v;
            b[4] = pent.nr();
        }
    }

    if (b[0]) {
        c.log(1, "You're holding:\n");
    }

    for (n = 0; n < 5; n++) {
        if (b[n]) {
            c.log(1, "Pentagram %3d, worth %5d point%s.\n", bv[n], (bv[n] * bv[n]) / 7 + 1, bv[n] == 1 ? "" : "s");
            exp += (bv[n] * bv[n]) / 7 + 1;
        }
    }
    c.set_data(CHD_PENTEXP, exp);
    c.log(1,
          "Your pentagrammas are worth a total of %d experience points. Note that only the highest 5 "
          "pentagrammas count towards your experience bonus.\n",
          exp);
    c.log(1, "There are %d pentagrammas total, of which %d are active.\n", tot, act);

    chlog(c.nr(), "Activated pentagram %d (%d of %d)", PentagramData(it).number(), act, game().pentagrams.needed());

    if (act >= game().pentagrams.needed()) {
        solved_pentagram(c, it.nr());
        return 0;
    }

    for (m = 1; m < 4; m++) {
        if ((co = it.data(m)) == 0 || Character(co).data(0) != it.nr() || Character(co)->used == USE_EMPTY ||
            Character(co).is_body()) {
            it.set_data(m, spawn_penta_enemy(it.nr()));
        }
    }

    return 1;
}

int BloodPentaKind::use(Character c, Item it) const
{
    if (!c) {
        return 0;
    }

    c.log(1, "You try to wipe off the blood, but it seems to be coming back slowly.\n");
    BloodPentagramData(it).set_state(1);
    it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();

    return 1;
}

void pentagram(int in)
{
    int n, cn;

    if (Item(in)->active) {
        return;
    }
    if (RANDOM(18)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = Item(in)->data[n]) == 0 || Character(cn)->data[0] != in || Character(cn)->used == USE_EMPTY ||
            Character(cn).is_body()) {
            Item(in)->data[n] = spawn_penta_enemy(in);
            break;
        }
    }
}

void BloodPentaKind::expire(Item it) const
{
    if (BloodPentagramData(it).state()) {
        BloodPentagramData(it).set_state(BloodPentagramData(it).state() + 1);
        if (BloodPentagramData(it).state() > 7) {
            BloodPentagramData(it).set_state(0);
        }
        it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();
    }
}
