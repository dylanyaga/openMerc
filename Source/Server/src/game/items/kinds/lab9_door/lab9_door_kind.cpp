/*
 * Lab9DoorKind (game/items/kinds/lab9_door/lab9_door_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/lab9_door/lab9_door_kind.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"

/* one way door in lab 9. mostly copied from use_door() */
/* data[3] = switch bank number (1..5) */
int Lab9DoorKind::use(Character c, Item it) const
{
    int temp, flags;

    if (Tile::at(it->x, it->y)->ch) {
        return 0;
    }

    // This statement allows free movement southward.
    if (!c) {
        it->active = 1; // just so it will close for sure
    } else if (!it->active && ((c->x > it->x) || (c->y < it->y))) {
        c.log(0, "It's locked and no key will open it.\n");
        return 0;
    }
    game().visibility.reset_go(it->x, it->y);
    game().map.remove_lights(it->x, it->y);

    game().map.area_sound(Character(), Character(), it->x, it->y, 10);

    if (!it->active) // open door
    {
        it->flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
        Lab9DoorData(it).set_closed(0);
    } else // close door
    {
        temp = it->temp;
        flags = ItemTemplate(temp)->flags & IF_SIGHTBLOCK;
        it->flags |= IF_MOVEBLOCK | flags;
        Lab9DoorData(it).set_closed(1);
        game().riddles.reset_bank(Lab9DoorData(it).bank(), false);
    }
    game().visibility.reset_go(it->x, it->y);
    game().map.add_lights(it->x, it->y);
    game().map.notice_see(c);

    return 1;
}
