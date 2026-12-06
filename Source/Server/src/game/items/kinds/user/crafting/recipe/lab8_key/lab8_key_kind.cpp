/*
 * Lab8KeyKind (game/items/kinds/user/crafting/recipe/lab8_key/lab8_key_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/recipe/lab8_key/lab8_key_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

/* CS, 991127: assemble lab8 key */
int Lab8KeyKind::use_by(Character c, Item it) const
{
    // data[0] = matching key part
    // data[1] = resulting key part
    // data[2] = (optional) other matching key part
    // data[3] = (optional) other resulting key part

    int in2, result = 0;
    in2 = c->citem;
    if (!in2 || (in2 & 0x80000000)) {
        c.log(1, "Nothing happens.\n");
        return 0;
    }
    Item part(in2);

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    // Check for one of the 1 or 2 matching parts
    if (Lab8KeyData(it).fits1() == part->temp) {
        result = Lab8KeyData(it).result1();
    }
    if (Lab8KeyData(it).fits2() == part->temp) {
        result = Lab8KeyData(it).result2();
    }
    if (result == 0) {
        c.log(0, "Those don't fit together.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", part->name, it->name);

    c.release(it);
    it->used = USE_EMPTY;

    c->citem = 0;
    part->used = USE_EMPTY;

    Item key = Item::create(result);
    key->flags |= IF_UPDATE;
    c.take(key);

    return 1;
}
