/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "game/items/item_behaviour.h"

void look_rat_eye(int cn, int in)
{
    int n;

    Character(cn).log(1, "%s\n", world.items[in].description);

    for (n = 0; n < 9; n++) {
        if (world.items[in].data[n]) {
            Character(cn).log(1, "The slot for a %s is free.\n", world.item_templates[world.items[in].data[n]].name);
        }
    }
}

void look_spell_scroll(int cn, int in)
{
    int n;

    Character(cn).log(1, "%s\n", world.items[in].description);

    n = world.items[in].data[IDD_SPELL_CHARGES];

    Character(cn).log(1, "There are %d charge%s left.\n", n, n == 1 ? "s" : "");
}

void look_driver(int cn, int in)
{
    const ItemBehaviour &behaviour = item_behaviour(world.items[in].driver);

    if (behaviour.look) {
        behaviour.look(cn, in);
    } else {
        xlog("Unknown look_driver %d", world.items[in].driver);
    }
}
