/*
 * IceKind (game/items/kinds/ice/ice_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/ice/ice_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "game/items/item_ticker.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

/* CS, 991114: ice melts */
const char *IceKind::wear_message(int state) const
{
    switch (state) {
    case 1:
        return "The %s %s is beginning to melt.\n";
    case 2:
        return "The %s %s is melting fairly rapidly.\n";
    case 3:
        return "The %s %s is melting down as you look and dripping water everywhere.\n";
    case 4:
        return "The %s %s has melted down to a small icy lump and large puddles of water.\n";
    case 5:
        return "The %s %s has completely melted away, leaving you all wet.\n";
    default:
        return "whatzit";
    }
}

/* CS, 991114: Age ice cloak more slowly if not worn */
bool IceKind::ages_in_backpack(int clock) const
{
    return clock % 4 == 0;
}
