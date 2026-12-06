/*
 * NecklaceKind (game/items/kinds/user/crafting/recipe/necklace/necklace_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/recipe/necklace/necklace_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int NecklaceKind::use_by(Character c, Item it) const
{
    int in2;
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

    tooth->used = USE_EMPTY;
    c->citem = 0;

    c.release(it);
    it->used = USE_EMPTY;

    Item longer = Item::create(it->temp + 1);
    longer->flags |= IF_UPDATE;
    c.take(longer);

    return 1;
}
