/*
 * LockpickKind (game/items/kinds/user/lockpick/lockpick_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/lockpick/lockpick_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"

int LockpickKind::use_by(Character c, Item it) const
{
    c.log(0, "You use cannot the lock-pick directly. Hold it under your mouse cursor and click on the door...\n");
    return 0;
}
