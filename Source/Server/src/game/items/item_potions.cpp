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
#include "core/funcs.h"

int PotionKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, in3 = 0;

    if (cn == 0) {
        return 0;
    }
    if ((in2 = world.chars[cn].citem) == 0 || (in2 & 0x80000000)) {
        Character(cn).log(0, "What do you want to do with it?\n");
        return 0;
    }

    if (world.items[in].carried == 0) {
        Character(cn).log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    chlog(cn, "Trying to mix %s with %s", world.items[in].name, world.items[in2].name);

    if (world.items[in].temp == IT_FLASK) // empty OK
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_GREENPOTION) // green
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_YELLOWPOTION) // yellow
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_BLUEPOTION) // blue
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_BLACKPOTION) // black
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_ORANGEPOTION) // orange
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_YELLOWGREENPOTION) // yellow green OK
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_REDGREENPOTION) // red green OK
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_BLUEGREENPOTION) // blue green OK
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_BLUEYELLOWGREENPOTION) // blue yellow green
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_BLUEREDGREENPOTION) // blue red green
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_REDYELLOWGREENPOTION) // jungle I
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else if (world.items[in].temp == IT_YELLOWTULIPPOTION) // yellow tulip
    {
        switch (world.items[in2].temp) {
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
            Character(cn).log(0, "Sorry?\n");
            return 0;
        }
    } else {
        Character(cn).log(0, "Sorry?\n");
        return 0;
    }

    in3 = Item::create(in3).nr();
    world.items[in3].flags |= IF_UPDATE;

    world.items[in2].used = USE_EMPTY;
    world.chars[cn].citem = 0;

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    Character(cn).take(Item(in3));

    return 1;
}
