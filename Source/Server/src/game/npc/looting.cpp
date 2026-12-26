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
 * Looting: an NPC searches the graves it can reach for something better than
 * what it wears, for potions it can use in a fight and for money.
 */
#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/world/direction.h"
#include "game/items/item_data.h"
#include "game/npc/driver.h"
#include "game/npc/looting.h"
#include "app/game.h"
#include "app/game_log.h"

namespace {

/* its values reach what the item asks for */
bool can_wear(Npc npc, Item it)
{
    for (int n = 0; n < MAXATTRIB; n++) {
        if (it->attrib[n][IB_REQUIRED] > npc->attrib[n][ST_BARE]) {
            return false;
        }
    }
    for (int n = 0; n < MAXSKILL; n++) {
        if (it->skill[n][IB_REQUIRED] > npc->skill[n][ST_BARE]) {
            return false;
        }
    }
    return std::ranges::none_of(POOLS, [&](const Pool &pool) {
        return (it.rec().*pool.of_item)[IB_REQUIRED] > (npc.rec().*pool.most)[ST_BARE];
    });
}

/* how good an item is to wear; 0 for none */
int appraise(Item it)
{
    int score = it->value / 10 + it->weapon[0] * 50 + it->armor[0] * 50 - it->damage_state;

    for (int n = 0; n < MAXATTRIB; n++) {
        score += it->attrib[n][IB_WORN] * 5;
    }
    return score;
}

/* what it still holds goes into the backpack, or away when that is full */
void empty_hand(Npc npc)
{
    if (npc.hand().empty()) {
        return;
    }
    chlog(npc.nr(), "have %s in citem", npc.hand().item()->name);
    if (npc.store_held() == -1) {
        npc.hand().item()->used = USE_EMPTY;
        npc.hand().clear();
    }
}

/* it takes the item with it, if it is a potion for a fight and the backpack is not nearly full */
bool pocket(Npc npc, Item it)
{
    if (npc->item[MAXINV - 2]) {
        return false;
    }
    empty_hand(npc);
    if (it->temp != IT_GREENLINGESSENCE && it->temp != IT_RATLINGESSENCE) {
        return false;
    }
    npc.hand().hold(it);
    it->carried = npc.nr();
    npc.store_held();
    return true;
}

/* nothing goes into the left hand (slot n) under a two-handed weapon */
bool left_hand_blocked(Npc npc, int n)
{
    return n == WN_LHAND && npc->worn[WN_RHAND] && (Item((int)npc->worn[WN_RHAND])->placement & PL_TWOHAND);
}

int free_backpack_slots(Npc npc)
{
    return (int)std::ranges::count(npc->item, 0u);
}

/* what it wears in slot n goes into the backpack; false: there is no room, it stays */
bool take_off(Npc npc, int n)
{
    chlog(npc.nr(), "storing item");
    npc.hand().hold(Item((int)npc->worn[n]));
    if (npc.store_held() == -1) {
        npc.hand().clear(); /* it stays worn, not in the hand as well */
        return false;
    }
    npc->worn[n] = 0;
    return true;
}

/* it wears the item in the first slot where it fits and beats what is worn there. A two-handed weapon also puts what is
   in the left hand into the backpack, if there is room for both */
bool equip(Npc npc, Item it)
{
    empty_hand(npc);

    for (int n = 0; n < MAXWORN; n++) {
        const Item worn((int)npc->worn[n]);

        if ((worn && appraise(it) <= appraise(worn)) || !it.fits_slot(n) || left_hand_blocked(npc, n) ||
            !can_wear(npc, it)) {
            continue;
        }
        const bool frees_left = n == WN_RHAND && (it->placement & PL_TWOHAND) && npc->worn[WN_LHAND];
        if (frees_left && free_backpack_slots(npc) < (worn ? 2 : 1)) {
            continue;
        }

        chlog(npc.nr(), "now wearing %s", it->name);
        if (frees_left) {
            take_off(npc, WN_LHAND);
        }
        if (worn && !take_off(npc, n)) {
            return false; /* the backpack is full: no more looting */
        }
        npc->worn[n] = (unsigned)it.nr();
        it->carried = npc.nr();
        npc.update();
        return true;
    }
    return false;
}

/* it stands beside the grave and faces it: takes one thing, or the money. Else it goes there. false: nothing left it
   wants */
bool search(Npc npc, Item grave)
{
    if (abs(npc->x - grave->x) + abs(npc->y - grave->y) > 1 ||
        direction_of(grave->x - npc->x, grave->y - npc->y) != npc->dir) {
        npc->misc_action = DR_USE;
        npc->misc_target1 = grave->x;
        npc->misc_target2 = grave->y;
        return true;
    }

    const Character dead((int)TombData(grave).body());

    for (auto [slot, it] : dead.worn()) {
        if (equip(npc, it)) {
            chlog(npc.nr(), "got %s from %s's grave", it->name, dead->name);
            dead->worn[slot] = 0;
            return true;
        }
    }
    for (auto [slot, it] : dead.inventory()) {
        if (equip(npc, it) || pocket(npc, it)) {
            chlog(npc.nr(), "got %s from %s's grave", it->name, dead->name);
            dead->item[slot] = 0;
            return true;
        }
    }
    if (dead->gold) {
        chlog(npc.nr(), "got %.2fG from %s's grave", dead->gold / 100.0, dead->name);
        npc->gold += dead->gold;
        dead->gold = 0;
        return true;
    }
    return false;
}

/* the graves it has searched, newest first */
bool has_searched(Npc npc, Item grave)
{
    return std::ranges::find(npc->npc_state.graves_seen, grave.nr()) != std::end(npc->npc_state.graves_seen);
}

void remember(Npc npc, Item grave)
{
    std::shift_right(std::begin(npc->npc_state.graves_seen), std::end(npc->npc_state.graves_seen), 1);
    npc->npc_state.graves_seen[0] = grave.nr();
}

} // namespace

bool loot_graves(Npc npc)
{
    if (npc->alignment >= 0 || !(globals()->flags & GF_LOOTING) || npc->temp == CT_COMPANION) {
        return false;
    }
    /* looking for one costs time: every 16th tick, unless it is at it */
    if ((npc.nr() & 15) != (globals()->ticker & 15) && !npc.has(CF_ISLOOTING)) {
        return false;
    }

    for (int y = max(npc->y - 8, 1); y < min(npc->y + 8, MAPY - 1); y++) {
        for (int x = max(npc->x - 8, 1); x < min(npc->x + 8, MAPX - 1); x++) {
            const Item grave = Tile::at(x, y).item();

            if (!grave || grave->temp != IT_TOMBSTONE ||
                !game().visibility.can_go(npc->x, npc->y, grave->x, grave->y) || !npc.sees(grave) ||
                has_searched(npc, grave)) {
                continue;
            }
            if (search(npc, grave)) {
                npc->flags |= CF_ISLOOTING;
            } else {
                remember(npc, grave);
                npc->flags &= ~CF_ISLOOTING;
            }
            return true;
        }
    }
    return false;
}
