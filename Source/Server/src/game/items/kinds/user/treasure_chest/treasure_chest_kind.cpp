/*
 * TreasureChestKind (game/items/kinds/user/treasure_chest/treasure_chest_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/treasure_chest/treasure_chest_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int TreasureChestKind::use_by(Character c, Item it) const
{
    int in2, n;
    if (it->active) {
        return 0;
    }

    for (n = 0; n < 10; n++) {
        if (!it.data(n)) {
            break;
        }
    }
    if (n == 0) {
        return 0;
    }

    n = RANDOM(n);
    n = it.data(n);

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    switch (n) {
    case IT_BRONZE_HELMET:
    case IT_BRONZE_ARMOR:
    case IT_STEEL_HELMET:
    case IT_STEEL_ARMOR:
    case IT_GOLDEN_HELMET:
    case IT_GOLDEN_ARMOR:
    case IT_CRYSTAL_HELMET:
    case IT_CRYSTAL_ARMOR:
    case IT_TITANIUM_HELMET:
    case IT_TITANIUM_ARMOR:
    case IT_EMERALD_HELMET:
    case IT_EMERALD_ARMOR:
        in2 = create_special_item(n);
        break;

    default:
        in2 = Item::create(n).nr();
        break;
    }

    Item found(in2);
    if (!found) {
        c.log(1, "It's empty...\n");
        return 1;
    }

    if (!hand_over(c, it, found, "Your backpack is full, so you can't take anything.\n")) {
        return 0;
    }

    return 1;
}
