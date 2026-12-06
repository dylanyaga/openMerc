/*
 * StatueKind (game/items/kinds/user/statue/statue_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/statue/statue_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

int StatueKind::use_by(Character c, Item it) const
{
    if (!it->carried) {
        return 0;
    }

    Character monster = Character::create(creature(), 1);
    if (!monster.place_near(c->x, c->y)) {
        monster->used = USE_EMPTY;
        c.log(0, "The %s could not materialize.\n", creature_name());
        return 0;
    }

    c.release(it);
    it->used = USE_EMPTY;

    monster.set_data(CHD_GROUP, 65536 + c.nr());     // set group
    monster.set_data(NPD_HELPGROUP, 65536 + c.nr()); // protect all other members of this group

    monster.set_data(CHD_MASTER, c.nr());                         // obey and protect char
    monster.set_data(NPD_FOLLOW, c.nr());                         // follow char
    monster.set_data(NPD_DIEAT, globals()->ticker + minutes(15)); // self destruction

    return 1;
}
