/*
 * Items in hand: giving what is held, storing it, wearing it, sorting the
 * inventory; whether an item may change hands and what it is worth.
 * Character and Item methods, declared in core/entity/character/character.h and
 * core/entity/item/item.h.
 */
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

bool Item::may_give() const
{
    Item in = *this;

    if (!in.sane()) {
        return true;
    }

    if (in->temp == IT_LAGSCROLL) {
        return false; // lag scroll
    }
    return true;
}

void Character::give_held_to(Character co) const
{
    Character cn = *this;
    int tmp, in;

    if (!cn->citem) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    in = cn->citem;

    cn->cerrno = ERR_SUCCESS;

    cn.update();
    co.update();

    if (in & 0x80000000) {
        tmp = in & 0x7FFFFFFF;
        co->gold += tmp;
        cn.log(1, "You give the gold to %s.\n", co->name);
        co.log(0, "You got %dG %dS from %s.\n", tmp / 100, tmp % 100, cn->name);
        if (cn.is_player()) {
            chlog(cn.nr(), "Gives %s (%d) %dG %dS", co->name, co.nr(), tmp / 100, tmp % 100);
        }

        co.notice_give(cn, 0, tmp);

        cn->citem = 0;

        cn.update();

        return;
    }

    if (!Item(in).may_give()) {
        cn.log(0, "You're not allowed to do that!\n");
        cn->misc_action = DR_IDLE;
        return;
    }

    chlog(cn.nr(), "Gives %s (%d) to %s (%d)", Item(in)->name, in, co->name, co.nr());

    if (Item(in)->driver == IDR_HOLYWATER && co.has(CF_UNDEAD)) {
        if (cn.has(CF_NOMAGIC)) {
            cn.log(0, "It doesn't work! An evil aura is present.\n");
            cn->misc_action = DR_IDLE;
            return;
        }
        co.hurt(cn, HolyWaterData(Item(in)).damage(), 2);
        Item(in)->used = USE_EMPTY;
        cn->citem = 0;
        return;
    }

    if (co.is_player() && (Item(in)->flags & IF_SHOPDESTROY)) {
        cn.log(0, "Beware! The gods see what you're doing.\n");
    }

    if (co->citem || co.is_building()) { // a builder's hand takes no items: take() refuses them
        tmp = co.take(Item(in));

        if (tmp) {
            cn->citem = 0;
            cn.log(1, "You give %s to %s.\n", Item(in)->name, co->name);
        } else {
            cn->misc_action = DR_IDLE;
        }
    } else {
        cn->citem = 0;
        co->citem = in;
        Item(in)->carried = co.nr();

        cn.update();

        cn.log(1, "You give %s to %s.\n", Item(in)->name, co->name);
    }
    co.notice_give(cn, in, 0);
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

    if (cn->citem & 0x80000000) {
        return -1;
    }

    for (n = 0; n < MAXINV; n++) {
        if (!cn->item[n]) {
            break;
        }
    }

    if (n == 40) {
        return -1;
    }

    cn->item[n] = cn->citem;
    cn->citem = 0;

    cn.update();

    return n;
}

int Character::swap_worn(int n) const
{
    Character cn = *this;
    int tmp, in, m;
    static const char *at_text[5] = {"not brave enough", "not determined enough", "not intuitive enough",
                                     "not agile enough", "not strong enough"};

    if (cn->citem & 0x80000000) {
        return -1;
    }

    if (n < 0 || n >= MAXWORN) {
        return -1; // sanity check
    }
    tmp = cn->citem;

    // check prerequisites:
    if (tmp) {
        if (Item(tmp)->driver == IDR_PERSONAL && PersonalData(Item(tmp)).owner() != (unsigned int)cn.nr()) {
            if (PersonalData(Item(tmp)).owner() == 0) {
                char buf[300];

                PersonalData(Item(tmp)).set_owner(cn.nr());

                sprintf(buf, "%s Engraved in it are the letters \"%s\".", Item(tmp)->description, cn->name);
                if (strlen(buf) < 200) {
                    copy_text(Item(tmp)->description, buf);
                }
            } else {
                cn.log(0, "The gods frown at your attempt to wear another ones %s.\n", Item(tmp)->reference);
                return -1;
            }
        }
        for (m = 0; m < MAXATTRIB; m++) {
            if (Item(tmp)->attrib[m][IB_REQUIRED] > cn->attrib[m][ST_BARE]) {
                cn.log(0, "You're %s to use that.\n", at_text[m]);
                return -1;
            }
        }
        for (m = 0; m < MAXSKILL; m++) {
            if (Item(tmp)->skill[m][IB_REQUIRED] > cn->skill[m][ST_BARE]) {
                cn.log(0, "You don't know how to use that.\n");
                return -1;
            }
            if (Item(tmp)->skill[m][IB_REQUIRED] && !cn->skill[m][ST_BARE]) {
                cn.log(0, "You don't know how to use that.\n");
                return -1;
            }
        }
        if (Item(tmp)->hp[IB_REQUIRED] > cn->hp[ST_BARE]) {
            cn.log(0, "You don't have enough life force to use that.\n");
            return -1;
        }
        if (Item(tmp)->end[IB_REQUIRED] > cn->end[ST_BARE]) {
            cn.log(0, "You don't have enough endurance to use that.\n");
            return -1;
        }
        if (Item(tmp)->mana[IB_REQUIRED] > cn->mana[ST_BARE]) {
            cn.log(0, "You don't have enough mana to use that.\n");
            return -1;
        }

        if ((Item(tmp)->driver == IDR_SKUAWEAPON && (cn->kindred & KIN_PURPLE)) ||
            (Item(tmp)->driver == IDR_PURPLEWEAPON && !(cn->kindred & KIN_PURPLE)) ||
            (Item(tmp)->driver == IDR_SEYANSWORD && !(cn->kindred & KIN_SEYAN_DU))) {
            cn.log(0, "Ouch. That hurt.\n");
            return -1;
        }

        if (Item(tmp)->min_rank > cn.rank()) {
            cn.log(0, "You're not experienced enough to use that.\n");
            return -1;
        }

        // check for correct placement:
        switch (n) {
        case WN_HEAD:
            if (!(Item(tmp)->placement & PL_HEAD)) {
                return -1;
            } else {
                break;
            }
        case WN_NECK:
            if (!(Item(tmp)->placement & PL_NECK)) {
                return -1;
            } else {
                break;
            }
        case WN_BODY:
            if (!(Item(tmp)->placement & PL_BODY)) {
                return -1;
            } else {
                break;
            }
        case WN_ARMS:
            if (!(Item(tmp)->placement & PL_ARMS)) {
                return -1;
            } else {
                break;
            }
        case WN_BELT:
            if (!(Item(tmp)->placement & PL_BELT)) {
                return -1;
            } else {
                break;
            }
        case WN_LEGS:
            if (!(Item(tmp)->placement & PL_LEGS)) {
                return -1;
            } else {
                break;
            }
        case WN_FEET:
            if (!(Item(tmp)->placement & PL_FEET)) {
                return -1;
            } else {
                break;
            }
        case WN_LHAND:
            if (!(Item(tmp)->placement & PL_SHIELD)) {
                return -1;
            }
            if ((in = cn->worn[WN_RHAND]) != 0 && (Item(in)->placement & PL_TWOHAND)) {
                return -1;
            }
            break;
        case WN_RHAND:
            if (!(Item(tmp)->placement & PL_WEAPON)) {
                return -1;
            }
            if ((Item(tmp)->placement & PL_TWOHAND) && cn->worn[WN_LHAND]) {
                return -1;
            }
            break;
        case WN_CLOAK:
            if (!(Item(tmp)->placement & PL_CLOAK)) {
                return -1;
            } else {
                break;
            }
        case WN_RRING:
        case WN_LRING:
            if (!(Item(tmp)->placement & PL_RING)) {
                return -1;
            } else {
                break;
            }
        default:
            return -1;
        }
    }

    cn->citem = cn->worn[n];
    cn->worn[n] = tmp;

    cn.update();

    return n;
}

/* the order of two inventory slots for sort_inventory(): items before
   empty slots, then by the letters of order, then by value and template */
static int compare_slots(const void *a, const void *b, void *arg)
{
    const char *order = (const char *)arg;
    int in, in2;
    const char *o;

    /* the slots of the packed character record: not 4-byte aligned */
    memcpy(&in, a, sizeof(in));
    memcpy(&in2, b, sizeof(in2));

    if (!in && !in2) {
        return 0;
    }

    if (in && !in2) {
        return -1;
    }
    if (!in && in2) {
        return 1;
    }

    for (o = order; *o; o++) {
        switch (*o) {
        case 'w':
            if ((Item(in)->flags & IF_WEAPON) && !(Item(in2)->flags & IF_WEAPON)) {
                return -1;
            }
            if (!(Item(in)->flags & IF_WEAPON) && (Item(in2)->flags & IF_WEAPON)) {
                return 1;
            }
            break;

        case 'a':
            if ((Item(in)->flags & IF_ARMOR) && !(Item(in2)->flags & IF_ARMOR)) {
                return -1;
            }
            if (!(Item(in)->flags & IF_ARMOR) && (Item(in2)->flags & IF_ARMOR)) {
                return 1;
            }
            break;

        case 'p':
            if ((Item(in)->flags & IF_USEDESTROY) && !(Item(in2)->flags & IF_USEDESTROY)) {
                return -1;
            }
            if (!(Item(in)->flags & IF_USEDESTROY) && (Item(in2)->flags & IF_USEDESTROY)) {
                return 1;
            }
            break;

        case 'h':
            if (Item(in)->hp[IB_WORN] > Item(in2)->hp[IB_WORN]) {
                return -1;
            }
            if (Item(in)->hp[IB_WORN] < Item(in2)->hp[IB_WORN]) {
                return 1;
            }
            break;

        case 'e':
            if (Item(in)->end[IB_WORN] > Item(in2)->end[IB_WORN]) {
                return -1;
            }
            if (Item(in)->end[IB_WORN] < Item(in2)->end[IB_WORN]) {
                return 1;
            }
            break;

        case 'm':
            if (Item(in)->mana[IB_WORN] > Item(in2)->mana[IB_WORN]) {
                return -1;
            }
            if (Item(in)->mana[IB_WORN] < Item(in2)->mana[IB_WORN]) {
                return 1;
            }
            break;

        case 'v':
            if (Item(in)->value > Item(in2)->value) {
                return -1;
            }
            if (Item(in)->value < Item(in2)->value) {
                return 1;
            }
            break;

        default:
            break;
        }
    }

    // fall back to sort by value
    if (Item(in)->value > Item(in2)->value) {
        return -1;
    }
    if (Item(in)->value < Item(in2)->value) {
        return 1;
    }

    if (Item(in)->temp > Item(in2)->temp) {
        return 1;
    }
    if (Item(in)->temp < Item(in2)->temp) {
        return -1;
    }

    return 0;
}

void Character::sort_inventory(const char *arg) const
{
    Character cn = *this;

    if (cn.is_building()) {
        cn.log(1, "Not in build-mode, dude.\n");
        return;
    }

    qsort_r(cn->item, MAXINV, sizeof(int), compare_slots, (void *)arg);

    cn.update();
}
