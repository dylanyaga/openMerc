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
#include <algorithm>
#include <iterator>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/characters/shop.h"
#include "app/game_log.h"
#include "game/items/item_data.h"
#include "game/quests/quest_items.h"
#include "game/quests/quest_view.h"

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

bool Shop::may_search(Character cn) const
{
    const Character co = keeper_;

    if (!co.is_body() || !co->corpse.owner || co->corpse.owner == cn.nr()) {
        return true;
    }
    const Character owner(co->corpse.owner);

    return cn.may_attack(owner, 0) || owner->player.allowed_looter == cn.nr();
}

bool Shop::shows(Character cn, Item it) const
{
    return it.is_quest_item() ? QuestItemData(it).owner() == cn.nr() : may_search(cn);
}

bool Shop::has_quest_item_for(Character cn) const
{
    for (auto [slot, it] : keeper_.inventory()) {
        if (it.is_quest_item() && shows(cn, it)) {
            return true;
        }
    }
    return false;
}

Item Shop::item_at(Character cn, int nr) const
{
    Character co = keeper_;

    if (!co.sane() || nr < 0 || nr >= SLOT_GOLD) {
        return Item();
    }
    if (!co.has(CF_MERCHANT) && !co.is_body()) {
        return Item();
    }
    if (!co.is_body() && !cn.can_talk_to(co)) {
        return Item();
    }
    if (co.is_body() && abs(cn->x - co->x) + abs(cn->y - co->y) > 1) {
        return Item();
    }
    if (nr >= MAXINV && !co.is_body()) {
        return Item();
    }
    const Item it = nr < MAXINV ? Item(co->item[nr]) : nr < SLOT_HAND ? Item(co->worn[nr - MAXINV]) : co.hand().item();

    return it && shows(cn, it) ? it : Item();
}

/* cn buys the thing from a merchant, or takes it from a body; false: he cannot afford it */
static bool hand_over(Character co, Character cn, Item thing)
{
    const bool bought = co.has(CF_MERCHANT);
    const int price = bought ? Shop::barter(cn, thing.value(), 1) : 0;

    if (cn->gold < price) {
        cn.log(0, "You cannot afford that.\n");
        return false;
    }
    if (quest_item_spare(cn, thing)) {
        cn.log(0, "You have all you need of these.\n");
        return true;
    }
    if (std::ranges::find(cn->item, 0u) == std::end(cn->item)) {
        cn.log(0, "You cannot %s the %s because your inventory is full.\n", bought ? "buy" : "take", thing->reference);
        return true;
    }
    co.release(thing);
    cn.take(thing);
    if (!bought) {
        chlog(cn.nr(), "Took %s", thing->name);
        cn.log(1, "You took a %s.\n", thing->reference);
        quest_item_taken(cn, thing);
        return true;
    }
    cn->gold -= price;
    chlog(cn.nr(), "Bought %s", thing->name);
    cn.log(1, "You bought a %s for %dG %dS.\n", thing->reference, price / 100, price % 100);
    return true;
}

void Shop::refresh(Character cn) const
{
    const Character co = keeper_;

    if (!co.sane() || !co.has(CF_MERCHANT) || co.is_body()) {
        return;
    }
    if (cn.can_talk_to(co)) {
        cn.look_at(co, 0, 0, 1);
    } else {
        send_close(cn, co);
    }
}

void Shop::trade(Character cn, int nr) const
{
    Character co = keeper_;
    int pr, flag = 0;

    if (!co.sane() || nr < 0 || nr >= 2 * SLOT_LOOK) {
        return;
    }
    if (!co.has(CF_MERCHANT) && !co.is_body()) {
        return;
    }
    if (!co.is_body() && !cn.can_talk_to(co)) {
        return;
    }
    if (co.is_body() && abs(cn->x - co->x) + abs(cn->y - co->y) > 1) {
        return;
    }

    if (!cn.hand().empty() && co.has(CF_MERCHANT)) {
        const Item in = cn.hand().item();

        if (cn.hand().holds_money()) {
            cn.log(0, "You want to sell money? Weird!\n");
            return;
        }
        if (in.is_quest_item()) {
            cn.log(0, "You still need that for a quest.\n");
            return;
        }

        const ItemTemplate wares(co->npc.sale[0]); /* buys what is of its first ware's kind */

        if ((in->flags & IF_ARMOR) && (wares->flags & IF_ARMOR)) {
            flag = 1;
        }
        if ((in->flags & IF_WEAPON) && (wares->flags & IF_WEAPON)) {
            flag = 1;
        }
        if ((in->flags & IF_MAGIC) && (wares->flags & IF_MAGIC)) {
            flag = 1;
        }
        if ((in->flags & IF_MISC) && (wares->flags & IF_MISC)) {
            flag = 1;
        }
        if (!flag) {
            cn.log(0, "%s doesn't buy those.\n", co->name);
            return;
        }
        pr = barter(cn, in.value(), 0);

        if (co->gold < pr) {
            cn.log(0, "%s cannot afford that.\n", co->reference);
            return;
        }
        cn.hand().clear();

        cn->gold += pr;

        if (!co.take(in)) { /* no room among the wares: nobody would have it */
            in->used = USE_EMPTY;
        }
        chlog(cn.nr(), "Sold %s", in->name);
        cn.log(1, "You sold a %s for %dG %dS.\n", in->reference, pr / 100, pr % 100);
    } else {
        const bool looks = nr >= SLOT_LOOK;
        const Item thing = item_at(cn, looks ? nr - SLOT_LOOK : nr);

        if (looks) {
            if (thing) {
                cn.log(1, "%s:\n", thing->name);
                cn.log(1, "%s\n", thing->description);
            }
        } else if (thing) {
            if (!hand_over(co, cn, thing)) {
                return;
            }
        } else if (nr == SLOT_GOLD && co.is_body() && co->gold && may_search(cn)) {
            cn->gold += co->gold;
            chlog(cn.nr(), "Took %dG %dS", co->gold / 100, co->gold % 100);
            cn.log(1, "You took %dG %dS.\n", co->gold / 100, co->gold % 100);
            co->gold = 0;
        }
    }
    if (Npc merchant = co.as_npc(); merchant && co.has(CF_MERCHANT)) { /* only NPC templates are merchants */
        merchant.restock_shop();
    }
    cn.look_at(co, 0, 0, 1);
}
