/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Putting items together: chains, the stone sword, rat eyes, rings, amulets, the Lab 8 key. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"

int NecklaceKind::use(Character c, Item it) const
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
    if (world.items[in2].temp != IT_LIZARDTOOTH) {
        Character(cn).log(0, "Sorry?\n");
        return 0;
    }

    if (world.items[in].temp >= world.items[in].data[IDD_NECKLACE_MAXTEMP]) {
        Character(cn).log(0, "It won't fit anymore.\n");
        return 0;
    }

    chlog(cn, "Added %s to %s", world.items[in2].name, world.items[in].name);

    in3 = world.items[in].temp + 1;

    in3 = Item::create(in3).nr();
    world.items[in3].flags |= IF_UPDATE;

    world.items[in2].used = USE_EMPTY;
    world.chars[cn].citem = 0;

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    Character(cn).take(Item(in3));

    return 1;
}

int StoneSwordKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n, in2;

    if (cn == 0) {
        return 0;
    }
    if (world.items[in].active) {
        return 0;
    }

    n = world.items[in].data[IDD_STONESWORD_TEMPLATE];

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    if (world.chars[cn].attrib[AT_STREN][5] < 100) {
        Character(cn).log(0, "You're not strong enough.\n");
        return 0;
    }

    in2 = Item::create(n).nr();

    chlog(cn, "Got %s from %s", world.items[in2].name, world.items[in].name);

    Character(cn).take(Item(in2));
    Character(cn).log(1, "You got a %s.\n", world.items[in2].reference);

    return 1;
}

int EyeCollectorKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, n;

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

    for (n = 0; n < 9; n++) {
        if (world.items[in].data[n] && world.items[in].data[n] == world.items[in2].temp) {
            break;
        }
    }
    if (n == 9) {
        Character(cn).log(0, "This doesnt fit.\n");
        return 0;
    }

    chlog(cn, "Added %s to %s", world.items[in2].name, world.items[in].name);

    world.items[in].data[n] = 0;
    world.items[in].sprite[0]++;
    world.items[in].flags |= IF_UPDATE;
    world.items[in].temp = 0;

    world.items[in2].used = USE_EMPTY;
    world.chars[cn].citem = 0;

    for (n = 0; n < 9; n++) {
        if (world.items[in].data[n]) {
            break;
        }
    }
    if (n == 9) {
        int in3;

        in3 = world.items[in].data[IDD_EYES_RESULT];

        in3 = Item::create(in3).nr();
        world.items[in3].flags |= IF_UPDATE;

        Character(cn).release(Item(in));
        world.items[in].used = USE_EMPTY;

        Character(cn).take(Item(in3));
    }

    return 1;
}

int RingPartKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int t1, t2, in2, r, in3;

    t1 = world.items[in].temp;

    in2 = world.chars[cn].citem;
    if (!in2) {
        t2 = 0;
    } else {
        t2 = world.items[in2].temp;
    }

    if (t1 == 360 && t2 == 0) {
        r = 337;
    } else if (t1 == 361 && t2 == 0) {
        r = 338;
    } else if (t1 == 337) // plain golden ring
    {
        switch (t2) {
        case 339:
            r = 362;
            break; // small ruby
        case 340:
            r = 363;
            break; // med ruby
        case 341:
            r = 364;
            break; // big ruby
        case 342:
            r = 365;
            break; // small emerald
        case 343:
            r = 366;
            break; // med emerald
        case 344:
            r = 367;
            break; // big emerald
        case 345:
            r = 368;
            break; // small saphire
        case 346:
            r = 369;
            break; // med saphire
        case 347:
            r = 370;
            break; // big saphire
        case 487:
            r = 490;
            break; // huge ruby
        case 488:
            r = 491;
            break; // huge emerald
        case 489:
            r = 492;
            break; // huge saphire
        default:
            return 0;
        }
    } else if (t1 == 338) // plain silver ring
    {
        switch (t2) {
        case 339:
            r = 348;
            break; // small ruby
        case 340:
            r = 349;
            break; // med ruby
        case 341:
            r = 350;
            break; // big ruby
        case 342:
            r = 351;
            break; // small emerald
        case 343:
            r = 352;
            break; // med emerald
        case 344:
            r = 353;
            break; // big emerald
        case 345:
            r = 354;
            break; // small saphire
        case 346:
            r = 355;
            break; // med saphire
        case 347:
            r = 356;
            break; // big saphire
        case 487:
        case 488:
        case 499:
            Character(cn).log(0, "This stone is too powerful for a silver ring.\n");
        default:
            return 0;
        }
    } else {
        return 0;
    }

    in3 = Item::create(r).nr();
    world.items[in3].flags |= IF_UPDATE;

    if (in2) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
    }

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    Character(cn).take(Item(in3));

    return 1;
}

int AmuletPartKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int t1, t2, in2, r, in3;

    t1 = world.items[in].temp;

    in2 = world.chars[cn].citem;
    if (!in2 || (in2 & 0x80000000)) {
        Character(cn).log(1, "Nothing happens.\n");
        return 0;
    }

    t2 = world.items[in2].temp;

    if (t1 == 471 && t2 == 472) {
        r = 476;
    } else if (t1 == 472 && t2 == 471) {
        r = 476;
    } else if (t1 == 471 && t2 == 473) {
        r = 474;
    } else if (t1 == 473 && t2 == 471) {
        r = 474;
    } else if (t1 == 472 && t2 == 473) {
        r = 475;
    } else if (t1 == 473 && t2 == 472) {
        r = 475;
    } else if (t1 == 471 && t2 == 475) {
        r = 466;
    } else if (t1 == 475 && t2 == 471) {
        r = 466;
    } else if (t1 == 472 && t2 == 474) {
        r = 466;
    } else if (t1 == 474 && t2 == 472) {
        r = 466;
    } else if (t1 == 473 && t2 == 476) {
        r = 466;
    } else if (t1 == 476 && t2 == 473) {
        r = 466;
    } else {
        Character(cn).log(1, "That doesn't fit.\n");
        return 0;
    }

    in3 = Item::create(r).nr();
    world.items[in3].flags |= IF_UPDATE;

    if (in2) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
    }

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    Character(cn).take(Item(in3));

    return 1;
}

/* CS, 991127: assemble lab8 key */
int Lab8KeyKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    // data[0] = matching key part
    // data[1] = resulting key part
    // data[2] = (optional) other matching key part
    // data[3] = (optional) other resulting key part

    int in2, in3 = 0;

    if (cn == 0) {
        return 0;
    }

    in2 = world.chars[cn].citem;
    if (!in2 || (in2 & 0x80000000)) {
        Character(cn).log(1, "Nothing happens.\n");
        return 0;
    }

    if (world.items[in].carried == 0) {
        Character(cn).log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    // Check for one of the 1 or 2 matching parts
    if (world.items[in].data[IDD_L8KEY_FITS1] == world.items[in2].temp) {
        in3 = world.items[in].data[IDD_L8KEY_RESULT1];
    }
    if (world.items[in].data[IDD_L8KEY_FITS2] == world.items[in2].temp) {
        in3 = world.items[in].data[IDD_L8KEY_RESULT2];
    }
    if (in3 == 0) {
        Character(cn).log(0, "Those don't fit together.\n");
        return 0;
    }

    chlog(cn, "Added %s to %s", world.items[in2].name, world.items[in].name);

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    world.chars[cn].citem = 0;
    world.items[in2].used = USE_EMPTY;

    in3 = Item::create(in3).nr();
    world.items[in3].flags |= IF_UPDATE;
    Character(cn).take(Item(in3));

    return 1;
}
