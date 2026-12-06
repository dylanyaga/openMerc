/*
 * StoneSwordKind (game/items/kinds/user/stone_sword/stone_sword_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/stone_sword/stone_sword_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int StoneSwordKind::use_by(Character c, Item it) const
{
    int n;
    if (it->active) {
        return 0;
    }

    n = StoneSwordData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    if (c->attrib[AT_STREN][ST_TOTAL] < 100) {
        c.log(0, "You're not strong enough.\n");
        return 0;
    }

    Item sword = Item::create(n);

    chlog(c.nr(), "Got %s from %s", sword->name, it->name);

    c.take(sword);
    c.log(1, "You got a %s.\n", sword->reference);

    return 1;
}
