/*
 * WaterPotKind (game/items/kinds/user/water_pot/water_pot_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/water_pot/water_pot_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int WaterPotKind::use_by(Character c, Item it) const
{
    int n, in3;
    if (it->active) {
        return 0;
    }

    if ((in3 = c->citem) == 0 || (in3 & 0x80000000)) {
        return 0;
    }
    Item water(in3);
    if (water->temp != WaterPotData(it).needs()) {
        return 0;
    }

    n = WaterPotData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    Item made = Item::create(n);

    if (!hand_over(c, it, made, "Your backpack is full, so you can't take the %s.\n")) {
        return 0;
    }

    water->used = USE_EMPTY;
    c->citem = 0;

    return 1;
}
