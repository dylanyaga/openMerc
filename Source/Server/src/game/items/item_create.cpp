/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that hand out other items or gold: chests, gold, graves (searching a body), piles, garbage cans. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"
#include "app/game.h"

int CreateItemKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, n;

    if (cn == 0) {
        return 0;
    }
    if (world.items[in].active) {
        return 0;
    }

    n = world.items[in].data[IDD_CREATE_TEMPLATE];

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    in2 = Item::create(n).nr();

    if (!Character(cn).take(Item(in2))) {
        Character(cn).log(0, "Your backpack is full, so you can't take the %s.\n", world.items[in2].reference);
        world.items[in2].used = USE_EMPTY;
        return 0;
    }
    Character(cn).log(1, "You got a %s.\n", world.items[in2].reference);
    chlog(cn, "Got %s from %s", world.items[in2].name, world.items[in].name);

    if (world.items[in].data[IDD_CREATE_PERSONAL] && world.items[in].driver == IDR_PERSONALCHEST) {
        char buf[300];

        Character(cn).log(0, "You feel yourself form a magical connection with the %s.\n", world.items[in2].reference);
        world.items[in2].data[IDD_PERSONAL_OWNER] = cn;

        sprintf(buf, "%s Engraved in it are the letters \"%s\".", world.items[in2].description, world.chars[cn].name);
        if (strlen(buf) < 200) {
            strcpy(world.items[in2].description, buf);
        }
    }

    if (world.items[in].driver == IDR_ATTACKTRIGGER) {
        game().map.area_notify(Character(cn), Character(), world.items[in].x, world.items[in].y, NT_HITME, cn, 0, 0, 0);
    }

    return 1;
}

int GoldChestKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n;

    if (cn == 0) {
        return 0;
    }
    if (world.items[in].active) {
        return 0;
    }

    n = world.items[in].data[IDD_GOLDCHEST_AMOUNT];

    Character(cn).log(1, "You got a %dG.\n", n);
    chlog(cn, "Got %dG from %s", n, world.items[in].name);
    world.chars[cn].gold += n * 100;

    return 1;
}

int WaterPotKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, n, in3;

    if (cn == 0) {
        return 0;
    }
    if (world.items[in].active) {
        return 0;
    }

    if ((in3 = world.chars[cn].citem) == 0 || (in3 & 0x80000000)) {
        return 0;
    }
    if (world.items[in3].temp != world.items[in].data[IDD_WATERPOT_NEEDS]) {
        return 0;
    }

    n = world.items[in].data[IDD_WATERPOT_TEMPLATE];

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    in2 = Item::create(n).nr();

    if (!Character(cn).take(Item(in2))) {
        Character(cn).log(0, "Your backpack is full, so you can't take the %s.\n", world.items[in2].reference);
        world.items[in2].used = USE_EMPTY;
        return 0;
    }
    Character(cn).log(1, "You got a %s.\n", world.items[in2].reference);
    chlog(cn, "Got %s from %s", world.items[in2].name, world.items[in].name);

    world.items[in3].used = USE_EMPTY;
    world.chars[cn].citem = 0;

    return 1;
}

int TreasureChestKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, n;

    if (cn == 0) {
        return 0;
    }
    if (world.items[in].active) {
        return 0;
    }

    for (n = 0; n < 10; n++) {
        if (!world.items[in].data[n]) {
            break;
        }
    }
    if (n == 0) {
        return 0;
    }

    n = RANDOM(n);
    n = world.items[in].data[n];

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    switch (n) {
    case 57:
    case 59:
    case 63:
    case 65:
    case 69:
    case 71:
    case 75:
    case 76:
    case 94:
    case 95:
    case 981:
    case 982:
        in2 = create_special_item(n);
        break;

    default:
        in2 = Item::create(n).nr();
        break;
    }

    if (!in2) {
        Character(cn).log(1, "It's empty...\n");
        return 1;
    }

    if (!Character(cn).take(Item(in2))) {
        Character(cn).log(0, "Your backpack is full, so you can't take anything.\n");
        world.items[in2].used = USE_EMPTY;
        return 0;
    }
    Character(cn).log(1, "You got a %s.\n", world.items[in2].reference);
    chlog(cn, "Got %s from %s", world.items[in2].name, world.items[in].name);

    return 1;
}

int TombKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int co, owner;

    co = world.items[in].data[IDD_TOMB_BODY];
    owner = world.chars[co].data[CHD_CORPSEOWNER];

    // prevent graverobbing by the unauthorized
    if (owner && owner != cn && !Character(cn).may_attack(Character(owner), 0) &&
        world.chars[owner].data[CHD_ALLOW] != cn) {
        Character(cn).log(0,
                          "This is %s's grave, not yours. "
                          "You may only search it with %s permission.\n",
                          world.chars[owner].name, HIS_HER(owner));
        if (IS_ACTIVECHAR(co) && world.chars[owner].x) {
            Character(owner).log(0,
                                 "%s just tried to search your grave. "
                                 "You must #ALLOW %s if you want %s to.\n",
                                 world.chars[cn].name, world.chars[cn].name, HIM_HER(cn));
        }
        return 0;
    }

    Character(cn).log(1, "You search the remains of %s.\n", world.chars[co].reference);
    Character(cn).look_at(Character(co), 0, 0, 1);
    return 1;
}

int StonePileKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, x, y, m, level, tmp, chance;
    static int find[] = {361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton

                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem

                         360, 341, 344, 347, 372, 372, 372, 487, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 488, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 489, 372, 372}; // gold, big jewels, gargoyle

    if (world.items[in].active) {
        return 0;
    }

    // destroy this object
    world.items[in].used = USE_EMPTY;
    x = world.items[in].x;
    y = world.items[in].y;
    m = x + y * MAPX;
    level = world.items[in].data[IDD_PILE_LEVEL];
    world.map[m].it = 0;

    // decide what the player's gonna find
    chance = 6;
    if (world.chars[cn].luck < 0) {
        chance++;
    }
    if (world.chars[cn].luck <= -100) {
        chance++;
    }
    if (world.chars[cn].luck <= -500) {
        chance++;
    }
    if (world.chars[cn].luck <= -1000) {
        chance++;
    }
    if (world.chars[cn].luck <= -2000) {
        chance++;
    }
    if (world.chars[cn].luck <= -3000) {
        chance++;
    }
    if (world.chars[cn].luck <= -4000) {
        chance++;
    }
    if (world.chars[cn].luck <= -6000) {
        chance++;
    }
    if (world.chars[cn].luck <= -8000) {
        chance++;
    }
    if (world.chars[cn].luck <= -10000) {
        chance++;
    }

    if (!RANDOM(chance)) // something there?
    {
        tmp = RANDOM(30) + level * 30;
        tmp = find[tmp];

        // create it and give it to player (unless it's the monster, then have it attack)
        in2 = Item::create(tmp).nr();
        if (world.items[in2].flags & IF_TAKE) // takeable object?
        {
            Character(cn).take(Item(in2));
            Character(cn).log(0, "You've found a %s!\n", world.items[in2].reference);
        } else // no? then it's an object which creates a monster
        {
            Item(in2).drop_at(x, y);
            fx_add_effect(FX_ITEMANIM, 16, in2, world.items[in2].data[0], 0);
        }
    }
    return 1;
}

int TrashCanKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in2, val;

    if (!cn) {
        return 0;
    }
    /* if no character, do nothing */

    if ((in2 = world.chars[cn].citem) == 0) {
        Character(cn).log(1, "You feel that you could dispose of unwanted items in this digusting garbage can.\n");
        return 0;
    }
    if (in2 & 0x80000000) {
        val = in2 & 0x7fffffff;
        world.chars[cn].citem = 0;

        Character(cn).log(1, "You disposed of %u gold and %u silver.\n", val / 100, val % 100);
    } else {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        /* JC, 000615: set item in hand to nothing, effectively destroying it */

        Character(cn).log(1, "You disposed of the %s.\n", world.items[in2].reference);
    }

    return 1;
}
