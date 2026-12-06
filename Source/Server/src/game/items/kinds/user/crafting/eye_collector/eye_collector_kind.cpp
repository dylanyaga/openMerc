/*
 * EyeCollectorKind (game/items/kinds/user/crafting/eye_collector/eye_collector_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/eye_collector/eye_collector_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int EyeCollectorKind::use_by(Character c, Item it) const
{
    int in2, n;
    if ((in2 = c->citem) == 0 || (in2 & 0x80000000)) {
        c.log(0, "What do you want to do with it?\n");
        return 0;
    }
    Item eye(in2);

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    for (n = 0; n < 9; n++) {
        if (it.data(n) && it.data(n) == eye->temp) {
            break;
        }
    }
    if (n == 9) {
        c.log(0, "This doesnt fit.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", eye->name, it->name);

    it.set_data(n, 0);
    it->sprite[0]++;
    it->flags |= IF_UPDATE;
    it->temp = 0;

    eye->used = USE_EMPTY;
    c->citem = 0;

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            break;
        }
    }
    if (n == 9) {
        Item done = Item::create(EyeCollectorData(it).result());
        done->flags |= IF_UPDATE;

        c.release(it);
        it->used = USE_EMPTY;

        c.take(done);
    }

    return 1;
}

void EyeCollectorKind::look(Character c, Item it) const
{
    int n;

    c.log(1, "%s\n", it->description);

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            c.log(1, "The slot for a %s is free.\n", ItemTemplate(it.data(n))->name);
        }
    }
}
