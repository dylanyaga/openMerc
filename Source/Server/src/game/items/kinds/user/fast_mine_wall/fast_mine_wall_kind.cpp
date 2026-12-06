/*
 * FastMineWallKind (game/items/kinds/user/fast_mine_wall/fast_mine_wall_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/fast_mine_wall/fast_mine_wall_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "game/effects/effect_kind.h"

int FastMineWallKind::use_by(Character c, Item it) const
{
    if (it->carried) {
        return 0;
    }

    fx_add_effect(FX_RESPAWNITEM, minutes(15), it->x, it->y, it->temp);

    game().visibility.reset_go(it->x, it->y);
    game().map.remove_lights(it->x, it->y);

    Tile::at(it->x, it->y)->it = 0;
    it->used = USE_EMPTY;

    game().visibility.reset_go(it->x, it->y);
    game().map.add_lights(it->x, it->y);

    return 1;
}
