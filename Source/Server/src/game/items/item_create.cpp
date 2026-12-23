/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Items that hand out other items or gold: chests, gold, graves (searching a body), piles, garbage cans. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int create_special_item(int temp)
{
    int in, mul = 1, spr;
    const char *pref, *suffix;

    in = Item::create(temp).nr();
    if (!in) {
        return 0;
    }

    Item(in)->temp = 0;

    switch (RANDOM(8)) {
    case 0:
        pref = "Shining ";
        Item(in)->light[0] += 10;
        break;
    case 1:
        pref = "Godly ";
        mul = 2;
        break;
    default:
        pref = "";
        break;
    }
    switch (RANDOM(8)) // SH 04.04.2000
    {                  //        switch(RANDOM(7)) {
    case 0:
        suffix = " of the Lion";
        Item(in)->attrib[AT_BRAVE][IB_WORN] += 4 * mul;
        break;
    case 1:
        suffix = " of the Snake";
        Item(in)->attrib[AT_WILL][IB_WORN] += 4 * mul;
        break;
    case 2:
        suffix = " of the Owl";
        Item(in)->attrib[AT_INT][IB_WORN] += 4 * mul;
        break;
    case 3:
        suffix = " of the Weasel";
        Item(in)->attrib[AT_AGIL][IB_WORN] += 4 * mul;
        break;
    case 4:
        suffix = " of the Bear";
        Item(in)->attrib[AT_STREN][IB_WORN] += 4 * mul;
        break;
    case 5:
        suffix = " of Magic";
        Item(in)->mana[IB_WORN] += 10 * mul;
        break;
    case 6:
        suffix = " of Life";
        Item(in)->hp[IB_WORN] += 10 * mul;
        break;
        /* Added by SoulHunter 04.04.2000 */
    case 7:
        suffix = " of Defence";
        Item(in)->armor[0] += 2 * mul;
        break;
        /* --end */
    default:
        suffix = "";
        break; // not reached!
    }

    switch (temp) {
    case IT_BRONZE_HELMET:
        spr = 840;
        break;
    case IT_BRONZE_ARMOR:
        spr = 845;
        break;
    case IT_STEEL_HELMET:
        spr = 830;
        break;
    case IT_STEEL_ARMOR:
        spr = 835;
        break;
    case IT_GOLDEN_HELMET:
        spr = 870;
        break;
    case IT_GOLDEN_ARMOR:
        spr = 875;
        break;
    case IT_CRYSTAL_HELMET:
        spr = 850;
        break;
    case IT_CRYSTAL_ARMOR:
        spr = 855;
        break;
    case IT_TITANIUM_HELMET:
        spr = 860;
        break;
    case IT_TITANIUM_ARMOR:
        spr = 865;
        break;
    case IT_EMERALD_HELMET:
        spr = 16860;
        break; // DY - Fix Special Emerald Helm
    case IT_EMERALD_ARMOR:
        spr = 16865;
        break; // DY - Special Emerald Armor
    default:
        spr = Item(in)->sprite[0];
        break;
    }

    Item(in)->sprite[0] = spr;
    Item(in)->max_damage = 0;

    const std::string name = Item(in)->name;
    /* cut to the fields (a prefix, a long template name and a suffix can be more than 39 characters) */
    Item it(in);
    snprintf(it->name, sizeof(it->name), "%s%s%s", pref, name.c_str(), suffix);
    snprintf(it->reference, sizeof(it->reference), "%s%s%s", pref, name.c_str(), suffix);
    snprintf(it->description, sizeof(it->description), "A %s%s%s.", pref, name.c_str(), suffix);
    Item(in)->name[0] = toupper((unsigned char)Item(in)->name[0]);

    return in;
}
