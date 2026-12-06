/*
 * GraveKind (game/items/kinds/grave/grave_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/grave/grave_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

int GraveKind::use(Character c, Item it) const
{
    int cc;

    // get previously spawned character
    cc = GraveData(it).spawned();
    // still alive? then don't spawn new one
    if (Character(cc).data(0) == it.nr() && !Character(cc).is_body() && Character(cc)->used) {
        return 1;
    }

    cc = Npc::spawn(CT_UNDEAD, 0).nr();
    if (!Character(cc).place_near(it->x, it->y)) {
        Character(cc).destroy_items();
        Character(cc)->used = USE_EMPTY;
        return 1;
    }

    // create link between item and character
    Character(cc).set_data(0, it.nr());
    GraveData(it).set_spawned(cc);

    return 1;
}
