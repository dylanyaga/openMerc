/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"

void EyeCollectorKind::look(Character c, Item it) const
{
    int n;

    c.log(1, "%s\n", it->description);

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            c.log(1, "The slot for a %s is free.\n", ItemTemplate(it.data(n))->name);
        }
    }
}

void SpellScrollKind::look(Character c, Item it) const
{
    int n;

    c.log(1, "%s\n", it->description);

    n = SpellData(it).charges();

    c.log(1, "There are %d charge%s left.\n", n, n == 1 ? "s" : "");
}

void Item::look_more(Character c) const
{
    item_kind(driver()).look(c, *this);
}

void ExplorerPointKind::describe_more(Character cn, Item it) const
{
    int percent;

    percent = min(100u, 100 * (cn->points_tot / 10) / (ExploreData(it).exp() + 1));

    if (percent < 50) {
        cn.log(2, "You sense that it's too early in your career to touch this pole.\n");
    } else if (percent < 70) {
        cn.log(2, "You sense that it's a bit early in your career to touch this pole.\n");
    }
}
