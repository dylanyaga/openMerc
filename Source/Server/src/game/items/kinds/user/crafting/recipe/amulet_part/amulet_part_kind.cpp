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

int AmuletPartKind::result(Character c, Item it, Item part) const
{
    int t1 = it->temp, t2 = part->temp, r;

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

    return r;
}

/* nothing (or money) in the hand */
int AmuletPartKind::alone(Character c, Item) const
{
    c.log(1, "Nothing happens.\n");
    return 0;
}
