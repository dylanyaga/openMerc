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
 * Items in hand: giving what is held, storing it, wearing it, sorting the
 * inventory; whether an item may change hands and what it is worth.
 * Character and Item methods, declared in core/entity/character.h and
 * core/entity/item.h.
 */
#include <algorithm>
#include <array>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/npc/driver.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/quests/quest_view.h"

bool Item::may_give() const
{
    Item in = *this;

    if (!in.sane()) {
        return true;
    }

    if (in->temp == IT_LAGSCROLL) {
        return false; // lag scroll
    }
    return !is_quest_item();
}

bool Item::is_quest_item() const
{
    return sane() && rec().driver == IDR_QUESTITEM;
}

void Character::give_held_to(Character co) const
{
    Character cn = *this;
    int tmp;

    if (cn.hand().empty()) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    const Item in = cn.hand().item();

    cn->cerrno = ERR_SUCCESS;

    cn.update();
    co.update();

    if (cn.hand().holds_money()) {
        tmp = cn.hand().money();
        co->gold += tmp;
        cn.log(1, "You give the gold to %s.\n", co->name);
        co.log(0, "You got %dG %dS from %s.\n", tmp / 100, tmp % 100, cn->name);
        if (cn.is_player()) {
            chlog(cn.nr(), "Gives %s (%d) %dG %dS", co->name, co.nr(), tmp / 100, tmp % 100);
        }

        co.notice_give(cn, 0, tmp);

        cn.hand().clear();

        cn.update();

        return;
    }

    if (in.is_quest_item() && quest_wants(cn, co, in->temp)) { /* the quest's page is open now */
        cn.hand().clear();
        if (!cn.take(in)) {
            cn.hand().hold(in);
        }
        cn->misc_action = DR_IDLE;
        return;
    }

    if (!in.may_give()) {
        cn.log(0, "You're not allowed to do that!\n");
        cn->misc_action = DR_IDLE;
        return;
    }

    chlog(cn.nr(), "Gives %s (%d) to %s (%d)", in->name, in.nr(), co->name, co.nr());

    if (in->driver == IDR_HOLYWATER && co.has(CF_UNDEAD)) {
        if (cn.has(CF_NOMAGIC)) {
            cn.log(0, "It doesn't work! An evil aura is present.\n");
            cn->misc_action = DR_IDLE;
            return;
        }
        co.hurt(cn, HolyWaterData(in).damage(), Blow::holy);
        in->used = USE_EMPTY;
        cn.hand().clear();
        return;
    }

    if (co.is_player() && (in->flags & IF_SHOPDESTROY)) {
        cn.log(0, "Beware! The gods see what you're doing.\n");
    }

    if (!co.hand().empty()) {
        tmp = co.take(in);

        if (tmp) {
            cn.hand().clear();
            cn.log(1, "You give %s to %s.\n", in->name, co->name);
        } else { /* he keeps it, and nobody is told that he gave it */
            cn->misc_action = DR_IDLE;
            cn.log(0, "%s has no room for it.\n", co->name);
            return;
        }
    } else {
        cn.hand().clear();
        co.hand().hold(in);
        in->carried = co.nr();

        cn.update();

        cn.log(1, "You give %s to %s.\n", in->name, co->name);
    }
    /* that was all he had to give: what he gets for it, or back, may come into his hand (receive()), and he would give
       that away as well, again and again */
    cn->misc_action = DR_IDLE;
    cn->last_action = ERR_SUCCESS;
    co.notice_give(cn, in.nr(), 0);
}

int Item::value() const
{
    Item in = *this;

    if (!in.sane()) {
        return 0;
    }
    return in->value;
}

int Character::store_held() const
{
    Character cn = *this;
    int n;

    if (cn.hand().holds_money()) {
        return -1;
    }

    for (n = 0; n < MAXINV; n++) {
        if (!cn->item[n]) {
            break;
        }
    }

    if (n == MAXINV) {
        return -1;
    }

    cn->item[n] = cn.hand().item().nr();
    cn.hand().clear();

    cn.update();

    return n;
}

/* the placement bit a worn slot needs; 0: nothing can be worn there */
static int slot_placement(int n)
{
    switch (n) {
    case WN_HEAD:
        return PL_HEAD;
    case WN_NECK:
        return PL_NECK;
    case WN_BODY:
        return PL_BODY;
    case WN_ARMS:
        return PL_ARMS;
    case WN_BELT:
        return PL_BELT;
    case WN_LEGS:
        return PL_LEGS;
    case WN_FEET:
        return PL_FEET;
    case WN_LHAND:
        return PL_SHIELD;
    case WN_RHAND:
        return PL_WEAPON;
    case WN_CLOAK:
        return PL_CLOAK;
    case WN_RRING:
    case WN_LRING:
        return PL_RING;
    default:
        return 0;
    }
}

bool Item::fits_slot(int n) const
{
    return (rec().placement & slot_placement(n)) != 0;
}

int Character::swap_worn(int n) const
{
    Character cn = *this;
    int m;
    static const char *at_text[5] = {"not brave enough", "not determined enough", "not intuitive enough",
                                     "not agile enough", "not strong enough"};

    if (cn.hand().holds_money()) {
        return -1;
    }

    if (n < 0 || n >= MAXWORN) {
        return -1; // sanity check
    }
    const Item tmp = cn.hand().item();

    // check prerequisites:
    if (tmp) {
        if (tmp->driver == IDR_PERSONAL && PersonalData(tmp).owner() != (unsigned int)cn.nr()) {
            if (PersonalData(tmp).owner() == 0) {
                char buf[300];

                PersonalData(tmp).set_owner(cn.nr());

                snprintf(buf, sizeof(buf), "%s Engraved in it are the letters \"%s\".", tmp->description, cn->name);
                if (strlen(buf) < 200) {
                    copy_text(tmp->description, buf);
                }
            } else {
                cn.log(0, "The gods frown at your attempt to wear another ones %s.\n", tmp->reference);
                return -1;
            }
        }
        for (m = 0; m < MAXATTRIB; m++) {
            if (tmp->attrib[m][IB_REQUIRED] > cn->attrib[m][ST_BARE]) {
                cn.log(0, "You're %s to use that.\n", at_text[m]);
                return -1;
            }
        }
        for (m = 0; m < MAXSKILL; m++) {
            if (tmp->skill[m][IB_REQUIRED] > cn->skill[m][ST_BARE]) {
                cn.log(0, "You don't know how to use that.\n");
                return -1;
            }
            if (tmp->skill[m][IB_REQUIRED] && !cn->skill[m][ST_BARE]) {
                cn.log(0, "You don't know how to use that.\n");
                return -1;
            }
        }
        if (tmp->hp[IB_REQUIRED] > cn->hp[ST_BARE]) {
            cn.log(0, "You don't have enough life force to use that.\n");
            return -1;
        }
        if (tmp->end[IB_REQUIRED] > cn->end[ST_BARE]) {
            cn.log(0, "You don't have enough endurance to use that.\n");
            return -1;
        }
        if (tmp->mana[IB_REQUIRED] > cn->mana[ST_BARE]) {
            cn.log(0, "You don't have enough mana to use that.\n");
            return -1;
        }

        if ((tmp->driver == IDR_SKUAWEAPON && (cn->kindred & KIN_PURPLE)) ||
            (tmp->driver == IDR_PURPLEWEAPON && !(cn->kindred & KIN_PURPLE)) ||
            (tmp->driver == IDR_SEYANSWORD && !(cn->kindred & KIN_SEYAN_DU))) {
            cn.log(0, "Ouch. That hurt.\n");
            return -1;
        }

        if (tmp->min_rank > cn.rank()) {
            cn.log(0, "You're not experienced enough to use that.\n");
            return -1;
        }

        // check for correct placement:
        if (!tmp.fits_slot(n)) {
            return -1;
        }
        if (const Item in(cn->worn[WN_RHAND]); n == WN_LHAND && in && (in->placement & PL_TWOHAND)) {
            return -1;
        }
        if (n == WN_RHAND && (tmp->placement & PL_TWOHAND) && cn->worn[WN_LHAND]) {
            return -1;
        }
    }

    cn.hand().hold(Item(cn->worn[n]));
    cn->worn[n] = tmp.nr();

    cn.update();

    return n;
}

/* what a letter of #sort's order looks at: the higher the number, the farther to the front */
static long long sort_key(char letter, Item it)
{
    switch (letter) {
    case 'w':
        return it.has(IF_WEAPON);
    case 'a':
        return it.has(IF_ARMOR);
    case 'p':
        return it.has(IF_USEDESTROY);
    case 'h':
        return it->hp[IB_WORN];
    case 'e':
        return it->end[IB_WORN];
    case 'm':
        return it->mana[IB_WORN];
    case 'v':
        return it->value;
    default:
        return 0;
    }
}

/* a lies before b in a sorted backpack: by the letters of the order, then the dearer one, then by template; what is
   empty comes last */
static bool sorts_before(Item a, Item b, const char *order)
{
    if (!a || !b) {
        return a && !b;
    }
    for (; *order; order++) {
        const long long of_a = sort_key(*order, a), of_b = sort_key(*order, b);
        if (of_a != of_b) {
            return of_a > of_b;
        }
    }
    return a->value != b->value ? a->value > b->value : a->temp < b->temp;
}

void Character::sort_inventory(const char *order) const
{
    std::array<Item, MAXINV> items;

    for (int n = 0; n < MAXINV; n++) {
        items[(size_t)n] = Item((int)rec().item[n]);
    }
    std::ranges::stable_sort(items, [order](Item a, Item b) { return sorts_before(a, b, order); });
    for (int n = 0; n < MAXINV; n++) {
        rec().item[n] = (unsigned int)items[(size_t)n].nr();
    }
    update();
}
