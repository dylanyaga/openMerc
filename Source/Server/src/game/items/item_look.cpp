/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "game/items/items.h"

void EyeCollectorKind::look(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n;

    Character(cn).log(1, "%s\n", world.items[in].description);

    for (n = 0; n < 9; n++) {
        if (world.items[in].data[n]) {
            Character(cn).log(1, "The slot for a %s is free.\n", world.item_templates[world.items[in].data[n]].name);
        }
    }
}

void SpellScrollKind::look(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n;

    Character(cn).log(1, "%s\n", world.items[in].description);

    n = world.items[in].data[IDD_SPELL_CHARGES];

    Character(cn).log(1, "There are %d charge%s left.\n", n, n == 1 ? "s" : "");
}

void look_driver(int cn, int in)
{
    item_kind(world.items[in].driver).look(Character(cn), Item(in));
}
