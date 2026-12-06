/*
 * SeyanDoorKind (game/items/kinds/door/seyan_door/seyan_door_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/door/seyan_door/seyan_door_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"

/* only the Seyan'du (and the game) open it */
int SeyanDoorKind::use(Character c, Item door) const
{
    if (c && !(c->kindred & KIN_SEYAN_DU)) {
        return 0;
    } else {
        return DoorKind::use(c, door);
    }
}
