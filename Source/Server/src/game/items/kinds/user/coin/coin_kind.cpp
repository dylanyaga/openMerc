/*
 * CoinKind (game/items/kinds/user/coin/coin_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/coin/coin_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"

/* a Black Stronghold coin part turns a quarter */
int CoinKind::use_by(Character c, Item coin) const
{
    CoinData(coin).set_rotation(CoinData(coin).rotation() + 1);
    if (CoinData(coin).rotation() > 3) {
        CoinData(coin).set_rotation(0);
    }
    coin->sprite[0] = CoinData(coin).sprite() + CoinData(coin).rotation();
    coin->flags |= IF_UPDATE;

    return 1;
}
