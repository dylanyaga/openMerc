/*
 * LeverKind (game/items/kinds/lever/lever_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/lever/lever_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"

/* switches the door (or other item) on the tile it names */
int LeverKind::use(Character c, Item lever) const
{
    Item target = Tile((int)LeverData(lever).target()).item();

    if (!target) {
        return 0;
    }
    if (target->active) {
        return 0;
    }

    target.use(Character(), false);
    target->active = target->duration;
    if (target->light[0] != target->light[1]) {
        game().map.add_light(target->x, target->y, target->light[1] - target->light[0]);
    }

    return 1;
}
