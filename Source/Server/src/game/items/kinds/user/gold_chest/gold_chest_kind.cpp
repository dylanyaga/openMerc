/*
 * GoldChestKind (game/items/kinds/user/gold_chest/gold_chest_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/gold_chest/gold_chest_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int GoldChestKind::use_by(Character c, Item it) const
{
    int n;
    if (it->active) {
        return 0;
    }

    n = GoldChestData(it).amount();

    c.log(1, "You got a %dG.\n", n);
    chlog(c.nr(), "Got %dG from %s", n, it->name);
    c->gold += n * 100;

    return 1;
}
