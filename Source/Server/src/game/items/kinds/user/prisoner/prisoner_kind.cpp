/*
 * PrisonerKind (game/items/kinds/user/prisoner/prisoner_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/prisoner/prisoner_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

int PrisonerKind::use_by(Character c, Item it) const
{
    if (it->active) {
        return 0;
    }
    Character prisoner = Npc::spawn(PrisonerData(it).template_nr(), 0);
    if (!prisoner) {
        return 0;
    }

    if (!prisoner.place_near(it->x, it->y)) {
        prisoner.destroy_items();
        prisoner->used = USE_EMPTY;
        return 0;
    }

    prisoner.set_data(0, c.nr());

    return 1;
}
