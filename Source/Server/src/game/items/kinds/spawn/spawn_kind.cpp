/*
 * SpawnKind (game/items/kinds/spawn/spawn_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/spawn/spawn_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

int SpawnKind::use(Character c, Item it) const
{
    int in2, temp;

    if (it->active) {
        return 0;
    }

    if (c.nr() && SpawnData(it).needs()) {
        if (!(in2 = c->citem) || (in2 & 0x80000000)) {
            return 0;
        }
        if (Item(in2)->temp != SpawnData(it).needs()) {
            return 0;
        }
        Item(in2)->used = USE_EMPTY;
        c->citem = 0;
    }

    if ((temp = SpawnData(it).template_nr()) != 0) {
        fx_add_effect(FX_RESPAWNTIMER, seconds(10), CharTemplate(temp)->x, CharTemplate(temp)->y, temp);
    }

    return 1;
}
