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
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"

static void boost_char(Character cn, int divi)
{
    int n, in, rank, exp;
    char buf[80];

    for (n = 0; n < MAXATTRIB; n++) {
        if (cn->attrib[n][0] > divi) {
            cn->attrib[n][0] += RANDOM(cn->attrib[n][0] / divi);
        }
    }
    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][0] > divi) {
            cn->skill[n][0] += RANDOM(cn->skill[n][0] / divi);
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

        sprintf(Item(in)->name, "Soulstone");
        sprintf(Item(in)->reference, "soulstone");
        sprintf(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, exp);

        Item(in)->data[IDD_SOUL_RANK] = rank;
        Item(in)->data[IDD_SOUL_EXP] = exp;
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

static int spawn_penta_enemy(int in)
{
    int cn, tmp;

    if (Item(in)->data[IDD_PENTA_LEVEL] == 10) {
        tmp = RANDOM(2) + 9;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 11) {
        tmp = RANDOM(2) + 11;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 17) {
        tmp = RANDOM(2) + 17;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 18) {
        tmp = RANDOM(2) + 18;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 21) {
        tmp = 22;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 22) {
        tmp = 23;
    } else if (Item(in)->data[IDD_PENTA_LEVEL] == 23) {
        tmp = 24;
    } else {
        tmp = RANDOM(3) - 1 + Item(in)->data[IDD_PENTA_LEVEL];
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
    Character(cn)->data[NPD_RESTPOS] = Item(in)->x + Item(in)->y * MAPX;
    Character(cn)->data[NPD_RANDWALK] = TICKS * 60 * 2;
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
    int n, bonus;

    bonus = (Item(in)->data[IDD_PENTA_NUMBER] * Item(in)->data[IDD_PENTA_NUMBER] * 3) / 7 + 1;
    cn->data[CHD_PENTEXP] += bonus;

    cn.log(0, "You solved the pentagram quest. Congratulations! You will get %d bonus experience points.\n", bonus);
    chlog(cn.nr(), "Solved pentagram quest");

    for (n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_EMPTY) {
            continue;
        }
        if (!(Character(n)->flags & (CF_PLAYER | CF_USURP))) {
            continue;
        }

        if (Character(n)->used == USE_ACTIVE) {
            if (n != cn.nr()) {
                Character(n).log(0, "%s solved the pentagram quest!\n", cn->name);
            }
        }

        if (Character(n)->data[CHD_PENTEXP]) {
            Character(n).give_exp(Character(n)->data[CHD_PENTEXP], 0, -1);
            Character(n)->data[CHD_PENTEXP] = 0;
        }
    }

    for (n = 1; n < MAXITEM; n++) {
        if (Item(n)->used == USE_EMPTY) {
            continue;
        }
        if (Item(n)->driver != IDR_PENTAGRAM) {
            continue;
        }
        if (Item(n)->active == 0) {
            if (Item(n)->light[0] != Item(n)->light[1] && Item(n)->x > 0) {
                game().map.add_light(Item(n)->x, Item(n)->y, Item(n)->light[1] - Item(n)->light[0]);
            }
        }
        Item(n)->duration = Item(n)->active = TICKS * (10 + RANDOM(20));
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
                    (Character(co)->flags & CF_BODY)) {
                    it.set_data(m, spawn_penta_enemy(it.nr()));
                }
            }
        }
        return 0;
    }

    r1 = c.rank();
    r2 = it.data(IDD_PENTA_LEVEL);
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

    v = it.data(IDD_PENTA_NUMBER);
    it.set_data(IDD_PENTA_ACTIVATOR, c.nr());
    it->duration = -1;

    c.log(1, "You activated the pentagram with the value %d. It is worth %d experience point%s.\n", v, (v * v) / 7 + 1,
          v == 1 ? "" : "s");

    for (n = 1; n < MAXITEM; n++) {
        if (Item(n)->used == USE_EMPTY) {
            continue;
        }
        if (Item(n)->driver != IDR_PENTAGRAM) {
            continue;
        }
        tot++;
        if (n != it.nr() && Item(n)->active != (unsigned int)-1) {
            continue;
        }
        act++;
        if (Item(n).data(IDD_PENTA_ACTIVATOR) != (unsigned int)c.nr()) {
            continue;
        }

        v = Item(n).data(IDD_PENTA_NUMBER);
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
            b[0] = n;
        } else if (v > bv[1]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = n;
        } else if (v > bv[2]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = n;
        } else if (v > bv[3]) {
            bv[4] = bv[3];
            bv[3] = v;
            b[4] = b[3];
            b[3] = n;
        } else if (v > bv[4]) {
            bv[4] = v;
            b[4] = n;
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

    chlog(c.nr(), "Activated pentagram %d (%d of %d)", it.data(IDD_PENTA_NUMBER), act, game().pentagrams.needed());

    if (act >= game().pentagrams.needed()) {
        solved_pentagram(c, it.nr());
        return 0;
    }

    for (m = 1; m < 4; m++) {
        if ((co = it.data(m)) == 0 || Character(co).data(0) != it.nr() || Character(co)->used == USE_EMPTY ||
            (Character(co)->flags & CF_BODY)) {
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
    it.set_data(IDD_BLOODPENTA_STATE, 1);
    it->sprite[0] = it.data(IDD_BLOODPENTA_SPRITE) + it.data(IDD_BLOODPENTA_STATE);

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
            (Character(cn)->flags & CF_BODY)) {
            Item(in)->data[n] = spawn_penta_enemy(in);
            break;
        }
    }
}

void BloodPentaKind::expire(Item it) const
{
    if (it.data(IDD_BLOODPENTA_STATE)) {
        it->data[IDD_BLOODPENTA_STATE]++;
        if (it.data(IDD_BLOODPENTA_STATE) > 7) {
            it.set_data(IDD_BLOODPENTA_STATE, 0);
        }
        it->sprite[0] = it.data(IDD_BLOODPENTA_SPRITE) + it.data(IDD_BLOODPENTA_STATE);
    }
}
