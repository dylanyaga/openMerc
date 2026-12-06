/*
 * AmuletPartKind (game/items/kinds/user/amulet_part/amulet_part_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/amulet_part/amulet_part_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int AmuletPartKind::use_by(Character c, Item it) const
{
    int t1, t2, in2, r;

    t1 = it->temp;

    in2 = c->citem;
    Item part(in2);
    if (!in2 || (in2 & 0x80000000)) {
        c.log(1, "Nothing happens.\n");
        return 0;
    }

    t2 = part->temp;

    if (t1 == 471 && t2 == 472) {
        r = 476;
    } else if (t1 == 472 && t2 == 471) {
        r = 476;
    } else if (t1 == 471 && t2 == 473) {
        r = 474;
    } else if (t1 == 473 && t2 == 471) {
        r = 474;
    } else if (t1 == 472 && t2 == 473) {
        r = 475;
    } else if (t1 == 473 && t2 == 472) {
        r = 475;
    } else if (t1 == 471 && t2 == 475) {
        r = 466;
    } else if (t1 == 475 && t2 == 471) {
        r = 466;
    } else if (t1 == 472 && t2 == 474) {
        r = 466;
    } else if (t1 == 474 && t2 == 472) {
        r = 466;
    } else if (t1 == 473 && t2 == 476) {
        r = 466;
    } else if (t1 == 476 && t2 == 473) {
        r = 466;
    } else {
        c.log(1, "That doesn't fit.\n");
        return 0;
    }

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;

    if (in2) {
        c->citem = 0;
        part->used = USE_EMPTY;
    }

    c.release(it);
    it->used = USE_EMPTY;

    c.take(made);

    return 1;
}
