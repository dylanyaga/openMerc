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

Item create_special_item(int temp)
{
    int mul = 1, spr;
    const char *pref, *suffix;

    const Item in = Item::create(temp);
    if (!in) {
        return in;
    }

    in->temp = 0;

    switch (RANDOM(8)) {
    case 0:
        pref = "Shining ";
        in->light[0] += 10;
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
        in->attrib[AT_BRAVE][IB_WORN] += 4 * mul;
        break;
    case 1:
        suffix = " of the Snake";
        in->attrib[AT_WILL][IB_WORN] += 4 * mul;
        break;
    case 2:
        suffix = " of the Owl";
        in->attrib[AT_INT][IB_WORN] += 4 * mul;
        break;
    case 3:
        suffix = " of the Weasel";
        in->attrib[AT_AGIL][IB_WORN] += 4 * mul;
        break;
    case 4:
        suffix = " of the Bear";
        in->attrib[AT_STREN][IB_WORN] += 4 * mul;
        break;
    case 5:
        suffix = " of Magic";
        in->mana[IB_WORN] += 10 * mul;
        break;
    case 6:
        suffix = " of Life";
        in->hp[IB_WORN] += 10 * mul;
        break;
    case 7:
        suffix = " of Defence";
        in->armor[0] += 2 * mul;
        break;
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
        spr = in->sprite[0];
        break;
    }

    in->sprite[0] = spr;
    in->max_damage = 0;

    const std::string name = in->name;
    /* cut to the fields (a prefix, a long template name and a suffix can be more than 39 characters) */
    snprintf(in->name, sizeof(in->name), "%s%s%s", pref, name.c_str(), suffix);
    snprintf(in->reference, sizeof(in->reference), "%s%s%s", pref, name.c_str(), suffix);
    snprintf(in->description, sizeof(in->description), "A %s%s%s.", pref, name.c_str(), suffix);
    in->name[0] = toupper((unsigned char)in->name[0]);

    return in;
}
