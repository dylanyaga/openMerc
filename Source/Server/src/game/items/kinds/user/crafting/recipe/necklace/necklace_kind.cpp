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

int NecklaceKind::result(Character c, Item it, Item tooth) const
{
    if (tooth->temp != IT_LIZARDTOOTH) {
        c.log(0, "Sorry?\n");
        return 0;
    }

    if (it->temp >= NecklaceData(it).maxtemp()) {
        c.log(0, "It won't fit anymore.\n");
        return 0;
    }

    return it->temp + 1;
}
