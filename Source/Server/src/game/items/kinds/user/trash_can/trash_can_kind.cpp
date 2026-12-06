/*
 * TrashCanKind (game/items/kinds/user/trash_can/trash_can_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/trash_can/trash_can_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int TrashCanKind::use_by(Character c, Item it) const
{
    int in2, val;
    /* if no character, do nothing */

    if (!c.hand().holds_money() && !c.hand().item()) { /* nothing, or a builder's marker */
        c.log(1, "You feel that you could dispose of unwanted items in this digusting garbage can.\n");
        return 0;
    }
    if (c.hand().holds_money()) {
        val = c.hand().money();
        c.hand().clear();

        c.log(1, "You disposed of %u gold and %u silver.\n", val / 100, val % 100);
    } else {
        in2 = c.hand().item().nr();
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        /* JC, 000615: set item in hand to nothing, effectively destroying it */

        c.log(1, "You disposed of the %s.\n", Item(in2)->reference);
    }

    return 1;
}
