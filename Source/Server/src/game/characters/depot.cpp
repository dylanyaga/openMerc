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
 * Depot: a player's bank depot and its rent (game/characters/depot.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/characters/depot.h"
#include "game/characters/look_message.h"
#include "app/game_log.h"

int Depot::cost(Item it)
{
    int in = it.nr();
    int cost;

    cost = 1;
    cost += Item(in)->value / 1600;
    cost += (Item(in)->power * Item(in)->power * Item(in)->power) / 16000;

    if (Item(in)->flags & IF_LABYDESTROY) {
        cost += 20000;
    }

    return cost;
}

int Depot::rent() const
{
    Character cn = owner_;
    int n, in, tmp = 0;

    for (n = 0; n < MAXDEPOT; n++) {
        if ((in = cn->depot[n]) != 0) {
            tmp += cost(Item(in));
        }
    }

    return tmp;
}

bool Depot::add(Item it) const
{
    Character cn = owner_;
    int in = it.nr();
    int n;

    for (n = 0; n < MAXDEPOT; n++) {
        if (!cn->depot[n]) {
            break;
        }
    }

    if (n == MAXDEPOT) {
        return 0;
    }

    cn->depot[n] = in;
    cn.update();

    return 1;
}

void Depot::pay_rent() const
{
    Character cn = owner_;
    int c, in, n, lv, ln, tmp;

    while (1) {
        c = rent();

        if (c > cn->data[CHD_BANK]) {
            lv = 99999999;
            ln = -1;
            for (n = 0; n < MAXDEPOT; n++) {
                if ((in = cn->depot[n]) != 0) {
                    tmp = Item(in).value();
                    if (tmp < lv) {
                        lv = tmp;
                        ln = n;
                    }
                }
            }
            if (ln == -1) {
                chlog(cn.nr(), "PANIC: depot forced sale failed!");
                return;
            }
            cn->data[CHD_BANK] += lv / 2;
            in = cn->depot[ln];
            Item(in)->used = USE_EMPTY;
            cn->depot[ln] = 0;
            cn->depot_sold++;
            chlog(cn.nr(), "Bank sold %s for %dG %dS to pay for depot (slot %d)", Item(in)->name, (lv / 2) / 100,
                  (lv / 2) % 100, ln);
        } else {
            cn->data[CHD_BANK] -= c;
            cn->depot_cost += c;
            break;
        }
    }
}

void Depot::use(Character cn, int nr) const
{
    Character co = owner_;
    int in, pr = 0;

    if (!co.sane() || nr < 0 || nr >= 2 * MAXDEPOT) { /* take slot n, or look at it (MAXDEPOT + n) */
        return;
    }
    if (cn != co) {
        return;
    }

    if (!(Tile::at(cn->x, cn->y).has(MF_BANK)) && !cn.is_god()) {
        cn.log(0, "You cannot access your depot outside a bank.\n");
        return;
    }

    if (!cn.hand().empty()) {
        in = cn.hand().item().nr();
        if (cn.hand().holds_money()) {
            cn.log(0, "Use #deposit to put money in the bank!\n");
            return;
        }

        if (!Item(in).may_give() || (Item(in)->flags & IF_NODEPOT)) {
            cn.log(0, "You are not allowed to do that!\n");
            return;
        }

        pr = cost(Item(in));

        if (add(Item(in))) {
            cn.hand().clear();
            cn.log(1, "You deposited %s. The rent is %dG %dS per Astonian day or %dG %dS per Earth day.\n",
                   Item(in)->reference, pr / 100, pr % 100, (pr * 18) / 100, (pr * 18) % 100);
            chlog(cn.nr(), "Deposited %s", Item(in)->name);
        }
    } else {
        if (nr < MAXDEPOT) {
            if ((in = co->depot[nr]) != 0) {
                if (cn.take(Item(in))) {
                    co->depot[nr] = 0;
                    cn.log(1, "You took the %s from your depot.\n", Item(in)->reference);
                    chlog(cn.nr(), "Took %s from depot", Item(in)->name);
                } else {
                    cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
                }
            }

        } else {
            nr -= MAXDEPOT;

            if ((in = co->depot[nr]) != 0) {
                cn.log(1, "%s:\n", Item(in)->name);
                cn.log(1, "%s\n", Item(in)->description);
            }
        }
    }
}

void Depot::show(Character cn) const
{
    Character co = owner_;
    int n, nr, in, pr, spr, m;
    char buf[16] = {};

    if (!co.sane()) {
        return;
    }
    if (cn != co) {
        return;
    }

    if (!(Tile::at(cn->x, cn->y).has(MF_BANK)) && !cn.is_god()) {
        cn.log(0, "You cannot access your depot outside a bank.\n");
        return;
    }

    nr = cn->player;

    if (look_is_framed(nr)) {
        merc_LookAt l = merc_LookAt_init_zero;

        l.worn_count = 14;
        for (n = 0; n < 14; n++) {
            l.worn[n] = 35;
        }
        l.sprite = co->sprite;
        l.points = co->points_tot;
        l.hp = co->hp[ST_TOTAL];
        l.end = (unsigned short)co->end[ST_TOTAL];
        l.a_hp = (unsigned short)from_milli(co->a_hp);
        l.a_end = (unsigned short)from_milli(co->a_end);
        l.cn = co.nr();
        l.depot = true;
        l.id = (unsigned short)co.identity();
        l.mana = (unsigned short)co->mana[ST_TOTAL];
        l.a_mana = (unsigned short)from_milli(co->a_mana);
        l.extended = true;
        if (Item(in = cn.hand().item().nr()).sane()) { // CS, 000205: a sane item (not money)
            l.pl_price = TICKS * cost(Item(in));
        }
        memcpy(l.name, co->name, strnlen(co->name, 15));
        send_look_message(nr, l);

        unsigned short sprite[MAXDEPOT] = {};
        unsigned price[MAXDEPOT] = {};

        for (m = 0; m < MAXDEPOT; m++) {
            if ((in = co->depot[m]) != 0) {
                sprite[m] = Item(in)->sprite[0];
                price[m] = TICKS * cost(Item(in));
            }
        }
        send_look_slots(nr, sprite, price, MAXDEPOT);
        return;
    }

    buf[0] = SV_LOOK1;
    put_u16(buf + 1, 35);
    put_u16(buf + 3, 35);
    put_u16(buf + 5, 35);
    put_u16(buf + 7, 35);
    put_u16(buf + 9, 35);
    put_u16(buf + 11, 35);
    put_u16(buf + 13, 35);
    put_u8(buf + 15, 0);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK2;

    put_u16(buf + 1, 35);
    put_u16(buf + 13, 35);

    put_u16(buf + 3, co->sprite);
    put_u32(buf + 5, co->points_tot);

    put_u32(buf + 9, co->hp[ST_TOTAL]);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK3;
    put_u16(buf + 1, co->end[ST_TOTAL]);
    put_u16(buf + 3, from_milli(co->a_hp));
    put_u16(buf + 5, from_milli(co->a_end));
    put_u16(buf + 7, co.nr() | 0x8000);
    put_u16(buf + 9, (unsigned short)co.identity());
    put_u16(buf + 11, co->mana[ST_TOTAL]);
    put_u16(buf + 13, from_milli(co->a_mana));

    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK4;
    put_u16(buf + 1, 35);
    put_u16(buf + 3, 35);
    put_u16(buf + 10, 35);
    put_u16(buf + 12, 35);
    put_u16(buf + 14, 35);
    put_u8(buf + 5, 1);

    // CS, 000205: Check for sane item (not money)
    if (Item(in = cn.hand().item().nr()).sane()) {
        pr = TICKS * cost(Item(in));
    } else {
        pr = 0;
    }

    put_u32(buf + 6, pr);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK5;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = co->name[n];
    }
    xsend(nr, (unsigned char *)buf, 16);

    for (n = 0; n < MAXDEPOT; n += 2) {
        buf[0] = SV_LOOK6;
        buf[1] = n;
        for (m = n; m < min(MAXDEPOT, n + 2); m++) {
            if ((in = co->depot[m]) != 0) {
                spr = Item(in)->sprite[0];
                pr = TICKS * cost(Item(in));
            } else {
                spr = pr = 0;
            }
            put_u16(buf + 2 + (m - n) * 6, spr);
            put_u32(buf + 4 + (m - n) * 6, pr);
        }
        xsend(nr, (unsigned char *)buf, 16);
    }
}
