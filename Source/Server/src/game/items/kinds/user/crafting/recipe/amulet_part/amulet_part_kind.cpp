/*
 * AmuletPartKind (game/items/kinds/user/crafting/recipe/amulet_part/amulet_part_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/recipe/amulet_part/amulet_part_kind.h"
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

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    t2 = part->temp;

    if (t1 == IT_AMULETPART1 && t2 == IT_AMULETPART2) {
        r = IT_AMULETPART12;
    } else if (t1 == IT_AMULETPART2 && t2 == IT_AMULETPART1) {
        r = IT_AMULETPART12;
    } else if (t1 == IT_AMULETPART1 && t2 == IT_AMULETPART3) {
        r = IT_AMULETPART13;
    } else if (t1 == IT_AMULETPART3 && t2 == IT_AMULETPART1) {
        r = IT_AMULETPART13;
    } else if (t1 == IT_AMULETPART2 && t2 == IT_AMULETPART3) {
        r = IT_AMULETPART23;
    } else if (t1 == IT_AMULETPART3 && t2 == IT_AMULETPART2) {
        r = IT_AMULETPART23;
    } else if (t1 == IT_AMULETPART1 && t2 == IT_AMULETPART23) {
        r = IT_SUN_AMULET;
    } else if (t1 == IT_AMULETPART23 && t2 == IT_AMULETPART1) {
        r = IT_SUN_AMULET;
    } else if (t1 == IT_AMULETPART2 && t2 == IT_AMULETPART13) {
        r = IT_SUN_AMULET;
    } else if (t1 == IT_AMULETPART13 && t2 == IT_AMULETPART2) {
        r = IT_SUN_AMULET;
    } else if (t1 == IT_AMULETPART3 && t2 == IT_AMULETPART12) {
        r = IT_SUN_AMULET;
    } else if (t1 == IT_AMULETPART12 && t2 == IT_AMULETPART3) {
        r = IT_SUN_AMULET;
    } else {
        c.log(1, "That doesn't fit.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", part->name, it->name);

    c->citem = 0;
    part->used = USE_EMPTY;

    c.release(it);
    it->used = USE_EMPTY;

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;
    c.take(made);

    return 1;
}
