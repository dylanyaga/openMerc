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
 * Shop: trading with merchants and looting bodies (game/characters/shop.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/characters/shop.h"
#include "app/game_log.h"

int Shop::barter(Character cn, int opr, int flag) // flag=1 merchant is selling, flag=0 merchant is buying
{
    int pr;

    if (flag) {
        pr = opr * 4 - (opr * cn->skill[SK_BARTER][ST_TOTAL]) / 50;
        if (pr < opr) {
            pr = opr;
        }
    } else {
        pr = opr / 4 + (opr * cn->skill[SK_BARTER][ST_TOTAL]) / 200;
        if (pr > opr) {
            pr = opr;
        }
    }

    return pr;
}

/* the slots a trade names (the client's shop and loot windows): the
   backpack, the worn slots, the hand, the gold; then the same again from
   SLOT_LOOK on, to look at the thing instead of taking it */
constexpr int SLOT_HAND = MAXINV + MAXWORN; /* 60 */
constexpr int SLOT_GOLD = SLOT_HAND + 1;
constexpr int SLOT_LOOK = MAXSHOP; /* 62, the slot after the gold */
static_assert(SLOT_LOOK == SLOT_GOLD + 1);

Item Shop::item_at(Character cn, int nr) const
{
    Character co = keeper_;

    if (!co.sane() || nr < 0 || nr >= SLOT_GOLD) {
        return Item();
    }
    if (!co.has(CF_MERCHANT) && !co.is_body()) {
        return Item();
    }
    if (!co.is_body() && !cn.sees(co)) {
        return Item();
    }
    if (co.is_body() && abs(cn->x - co->x) + abs(cn->y - co->y) > 1) {
        return Item();
    }
    if (nr < MAXINV) {
        return Item(co->item[nr]);
    }
    if (!co.is_body()) {
        return Item();
    }
    if (nr < SLOT_HAND) {
        return Item(co->worn[nr - MAXINV]);
    }
    return nr == SLOT_HAND ? co.hand().item() : Item();
}

void Shop::trade(Character cn, int nr) const
{
    Character co = keeper_;
    int in, pr, in2, flag = 0, tmp;

    if (!co.sane() || nr < 0 || nr >= 2 * SLOT_LOOK) {
        return;
    }
    if (!co.has(CF_MERCHANT) && !co.is_body()) {
        return;
    }
    if (!co.is_body() && !cn.sees(co)) {
        return;
    }
    if (co.is_body() && abs(cn->x - co->x) + abs(cn->y - co->y) > 1) {
        return;
    }

    if (!cn.hand().empty() && co.has(CF_MERCHANT)) {
        in = cn.hand().item().nr();
        if (cn.hand().holds_money()) {
            cn.log(0, "You want to sell money? Weird!\n");
            return;
        }

        in2 = co->npc.sale[0];
        if ((Item(in)->flags & IF_ARMOR) && (ItemTemplate(in2)->flags & IF_ARMOR)) {
            flag = 1;
        }
        if ((Item(in)->flags & IF_WEAPON) && (ItemTemplate(in2)->flags & IF_WEAPON)) {
            flag = 1;
        }
        if ((Item(in)->flags & IF_MAGIC) && (ItemTemplate(in2)->flags & IF_MAGIC)) {
            flag = 1;
        }
        if ((Item(in)->flags & IF_MISC) && (ItemTemplate(in2)->flags & IF_MISC)) {
            flag = 1;
        }
        if (!flag) {
            cn.log(0, "%s doesn't buy those.\n", co->name);
            return;
        }
        pr = barter(cn, Item(in).value(), 0);

        if (co->gold < pr) {
            cn.log(0, "%s cannot afford that.\n", co->reference);
            return;
        }
        cn.hand().clear();

        cn->gold += pr;

        co.take(Item(in));
        chlog(cn.nr(), "Sold %s", Item(in)->name);
        cn.log(1, "You sold a %s for %dG %dS.\n", Item(in)->reference, pr / 100, pr % 100);

        tmp = Item(in)->temp;
        if (tmp > 0 && tmp < MAXTITEM) {
            ItemTemplate(tmp)->t_sold++;
        }
    } else {
        if (nr < SLOT_LOOK) {
            if (nr < MAXINV) {
                if ((in = co->item[nr]) != 0) {
                    if (co.has(CF_MERCHANT)) {
                        pr = barter(cn, Item(in).value(), 1);
                        if (cn->gold < pr) {
                            cn.log(0, "You cannot afford that.\n");
                            return;
                        }
                    } else {
                        pr = 0;
                    }
                    co.release(Item(in));
                    if (cn.take(Item(in))) {
                        if (co.has(CF_MERCHANT)) {
                            cn->gold -= pr;

                            chlog(cn.nr(), "Bought %s", Item(in)->name);
                            cn.log(1, "You bought a %s for %dG %dS.\n", Item(in)->reference, pr / 100, pr % 100);

                            tmp = Item(in)->temp;
                            if (tmp > 0 && tmp < MAXTITEM) {
                                ItemTemplate(tmp)->t_bought++;
                            }
                        } else {
                            chlog(cn.nr(), "Took %s", Item(in)->name);
                            cn.log(1, "You took a %s.\n", Item(in)->reference);
                        }
                    } else {
                        co.take(Item(in));
                        if (co.has(CF_MERCHANT)) {
                            cn.log(0, "You cannot buy the %s because your inventory is full.\n", Item(in)->reference);
                        } else {
                            cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
                        }
                    }
                }
            } else if (nr < SLOT_HAND) {
                if (co.is_body() && (in = co->worn[nr - MAXINV]) != 0) {
                    co.release(Item(in));
                    if (cn.take(Item(in))) {
                        chlog(cn.nr(), "Took %s", Item(in)->name);
                        cn.log(1, "You took a %s.\n", Item(in)->reference);
                    } else {
                        co.take(Item(in));
                        cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
                    }
                }
            } else if (nr == SLOT_HAND) {
                if (co.is_body() && (in = co.hand().item().nr()) != 0) {
                    co.release(Item(in));
                    if (cn.take(Item(in))) {
                        chlog(cn.nr(), "Took %s", Item(in)->name);
                        cn.log(1, "You took a %s.\n", Item(in)->reference);
                    } else {
                        co.take(Item(in));
                        cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
                    }
                }
            } else {
                if (co.is_body() && co->gold) {
                    cn->gold += co->gold;
                    chlog(cn.nr(), "Took %dG %dS", co->gold / 100, co->gold % 100);
                    cn.log(1, "You took %dG %dS.\n", co->gold / 100, co->gold % 100);
                    co->gold = 0;
                }
            }
        } else {
            nr -= SLOT_LOOK;

            if (nr < MAXINV) {
                if ((in = co->item[nr]) != 0) {
                    cn.log(1, "%s:\n", Item(in)->name);
                    cn.log(1, "%s\n", Item(in)->description);
                }
            } else if (nr < SLOT_HAND) {
                if (co.is_body() && (in = co->worn[nr - MAXINV]) != 0) {
                    cn.log(1, "%s:\n", Item(in)->name);
                    cn.log(1, "%s\n", Item(in)->description);
                }
            } else {
                if (co.is_body() && (in = co.hand().item().nr()) != 0) {
                    cn.log(1, "%s:\n", Item(in)->name);
                    cn.log(1, "%s\n", Item(in)->description);
                }
            }
        }
    }
    if (Npc merchant = co.as_npc(); merchant && co.has(CF_MERCHANT)) { /* only NPC templates are merchants */
        merchant.restock_shop();
    }
    cn.look_at(co, 0, 0, 1);
}
