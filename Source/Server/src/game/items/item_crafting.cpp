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
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "app/game_log.h"

int NecklaceKind::use(Character c, Item it) const
{
    int in2;

    if (!c) {
        return 0;
    }
    if ((in2 = c->citem) == 0 || (in2 & 0x80000000)) {
        c.log(0, "What do you want to do with it?\n");
        return 0;
    }
    Item tooth(in2);

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }
    if (tooth->temp != IT_LIZARDTOOTH) {
        c.log(0, "Sorry?\n");
        return 0;
    }

    if (it->temp >= NecklaceData(it).maxtemp()) {
        c.log(0, "It won't fit anymore.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", tooth->name, it->name);

    Item longer = Item::create(it->temp + 1);
    longer->flags |= IF_UPDATE;

    tooth->used = USE_EMPTY;
    c->citem = 0;

    c.release(it);
    it->used = USE_EMPTY;

    c.take(longer);

    return 1;
}

int StoneSwordKind::use(Character c, Item it) const
{
    int n;

    if (!c) {
        return 0;
    }
    if (it->active) {
        return 0;
    }

    n = StoneSwordData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    if (c->attrib[AT_STREN][ST_TOTAL] < 100) {
        c.log(0, "You're not strong enough.\n");
        return 0;
    }

    Item sword = Item::create(n);

    chlog(c.nr(), "Got %s from %s", sword->name, it->name);

    c.take(sword);
    c.log(1, "You got a %s.\n", sword->reference);

    return 1;
}

int EyeCollectorKind::use(Character c, Item it) const
{
    int in2, n;

    if (!c) {
        return 0;
    }

    if ((in2 = c->citem) == 0 || (in2 & 0x80000000)) {
        c.log(0, "What do you want to do with it?\n");
        return 0;
    }
    Item eye(in2);

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    for (n = 0; n < 9; n++) {
        if (it.data(n) && it.data(n) == eye->temp) {
            break;
        }
    }
    if (n == 9) {
        c.log(0, "This doesnt fit.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", eye->name, it->name);

    it.set_data(n, 0);
    it->sprite[0]++;
    it->flags |= IF_UPDATE;
    it->temp = 0;

    eye->used = USE_EMPTY;
    c->citem = 0;

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            break;
        }
    }
    if (n == 9) {
        Item done = Item::create(EyeCollectorData(it).result());
        done->flags |= IF_UPDATE;

        c.release(it);
        it->used = USE_EMPTY;

        c.take(done);
    }

    return 1;
}

int RingPartKind::use(Character c, Item it) const
{
    int t1, t2, r;

    t1 = it->temp;

    Item gem = c.held_item(); /* none for money in the hand (it was read as an item number: a crash) */
    if (!gem) {
        t2 = 0;
    } else {
        t2 = gem->temp;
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
            c.log(0, "This stone is too powerful for a silver ring.\n");
        default:
            return 0;
        }
    } else {
        return 0;
    }

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;

    if (gem) {
        c->citem = 0;
        gem->used = USE_EMPTY;
    }

    c.release(it);
    it->used = USE_EMPTY;

    c.take(made);

    return 1;
}

int AmuletPartKind::use(Character c, Item it) const
{
    int t1, t2, in2, r;

    t1 = it->temp;

    in2 = c->citem;
    Item part(in2);
    if (!in2 || (in2 & 0x80000000)) {
        c.log(1, "Nothing happens.\n");
        return 0;
    }

    t2 = part->temp;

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
        c.log(1, "That doesn't fit.\n");
        return 0;
    }

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;

    if (in2) {
        c->citem = 0;
        part->used = USE_EMPTY;
    }

    c.release(it);
    it->used = USE_EMPTY;

    c.take(made);

    return 1;
}

/* CS, 991127: assemble lab8 key */
int Lab8KeyKind::use(Character c, Item it) const
{
    // data[0] = matching key part
    // data[1] = resulting key part
    // data[2] = (optional) other matching key part
    // data[3] = (optional) other resulting key part

    int in2, result = 0;

    if (!c) {
        return 0;
    }

    in2 = c->citem;
    if (!in2 || (in2 & 0x80000000)) {
        c.log(1, "Nothing happens.\n");
        return 0;
    }
    Item part(in2);

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    // Check for one of the 1 or 2 matching parts
    if (Lab8KeyData(it).fits1() == part->temp) {
        result = Lab8KeyData(it).result1();
    }
    if (Lab8KeyData(it).fits2() == part->temp) {
        result = Lab8KeyData(it).result2();
    }
    if (result == 0) {
        c.log(0, "Those don't fit together.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", part->name, it->name);

    c.release(it);
    it->used = USE_EMPTY;

    c->citem = 0;
    part->used = USE_EMPTY;

    Item key = Item::create(result);
    key->flags |= IF_UPDATE;
    c.take(key);

    return 1;
}
