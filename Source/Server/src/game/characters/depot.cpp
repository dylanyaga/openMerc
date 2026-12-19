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

        if (c > cn->player.bank) {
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
            cn->player.bank += lv / 2;
            in = cn->depot[ln];
            Item(in)->used = USE_EMPTY;
            cn->depot[ln] = 0;
            cn->depot_sold++;
            chlog(cn.nr(), "Bank sold %s for %dG %dS to pay for depot (slot %d)", Item(in)->name, (lv / 2) / 100,
                  (lv / 2) % 100, ln);
        } else {
            cn->player.bank -= c;
            cn->depot_cost += c;
            break;
        }
    }
}

Item Depot::item_at(Character cn, int nr) const
{
    Character co = owner_;

    if (!co.sane() || nr < 0 || nr >= MAXDEPOT || cn != co) {
        return Item();
    }
    if (!(Tile::at(cn->x, cn->y).has(MF_BANK)) && !cn.is_god()) {
        return Item();
    }
    return Item(co->depot[nr]);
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
    int n, nr, in, m;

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

    nr = cn->connection;

    {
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
    }
}
