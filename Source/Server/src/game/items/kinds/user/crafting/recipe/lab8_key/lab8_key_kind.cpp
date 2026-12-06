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

/* CS, 991127: assemble lab8 key */
int Lab8KeyKind::result(Character c, Item it, Item part) const
{
    // data[0] = matching key part
    // data[1] = resulting key part
    // data[2] = (optional) other matching key part
    // data[3] = (optional) other resulting key part

    int result = 0;

    // Check for one of the 1 or 2 matching parts
    if (Lab8KeyData(it).fits1() == part->temp) {
        result = Lab8KeyData(it).result1();
    }
    if (Lab8KeyData(it).fits2() == part->temp) {
        result = Lab8KeyData(it).result2();
    }
    if (result == 0) {
        c.log(0, "Those don't fit together.\n");
    }
    return result;
}

/* nothing (or money) in the hand */
int Lab8KeyKind::alone(Character c, Item) const
{
    c.log(1, "Nothing happens.\n");
    return 0;
}
