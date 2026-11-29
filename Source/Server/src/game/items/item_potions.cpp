/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Mixing potions. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game_log.h"

int PotionKind::use(Character c, Item it) const
{
    int in2, in3 = 0;

    if (!c) {
        return 0;
    }
    if ((in2 = c->citem) == 0 || (in2 & 0x80000000)) {
        c.log(0, "What do you want to do with it?\n");
        return 0;
    }

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    Item herb(in2);
    chlog(c.nr(), "Trying to mix %s with %s", it->name, herb->name);

    if (it->temp == IT_FLASK) // empty OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_HEALPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_MANAPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLUEPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_YELLOWPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_GREENPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_REDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_YELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_YELLOWTULIPPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_GREENPOTION) // green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_ORANGEPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWPOTION) // yellow
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_ORANGEPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEPOTION) // blue
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLACKPOTION) // black
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_ORANGEPOTION) // orange
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_LIFEPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWGREENPOTION) // yellow green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_REDYELLOWGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEYELLOWGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_REDGREENPOTION) // red green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEREDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_REDYELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEGREENPOTION) // blue green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLUEREDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLUEYELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEYELLOWGREENPOTION) // blue yellow green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEREDGREENPOTION) // blue red green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_REDYELLOWGREENPOTION) // jungle I
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWTULIPPOTION) // yellow tulip
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else {
        c.log(0, "Sorry?\n");
        return 0;
    }

    Item potion = Item::create(in3);
    potion->flags |= IF_UPDATE;

    herb->used = USE_EMPTY;
    c->citem = 0;

    c.release(it);
    it->used = USE_EMPTY;

    c.take(potion);

    return 1;
}
