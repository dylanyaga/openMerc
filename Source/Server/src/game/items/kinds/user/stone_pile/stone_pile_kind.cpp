/*
 * StonePileKind (game/items/kinds/user/stone_pile/stone_pile_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/stone_pile/stone_pile_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"

int StonePileKind::use_by(Character c, Item it) const
{
    int x, y, m, level, tmp, chance;
    static int find[] = {361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton
                         361, 361, 339, 342, 345, 339, 342, 345, 359, 359, // silver, small jewels, skeleton

                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem
                         361, 361, 361, 340, 343, 346, 371, 371, 371, 371, // silver, med jewels, golem

                         360, 341, 344, 347, 372, 372, 372, 487, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 488, 372, 372,  // gold, big jewels, gargoyle
                         360, 341, 344, 347, 372, 372, 372, 489, 372, 372}; // gold, big jewels, gargoyle

    if (it->active) {
        return 0;
    }

    // destroy this object
    it->used = USE_EMPTY;
    x = it->x;
    y = it->y;
    m = XY2M(x, y);
    level = StonePileData(it).level();
    Tile(m)->it = 0;

    // decide what the player's gonna find
    chance = 6;
    if (c->luck < 0) {
        chance++;
    }
    if (c->luck <= -100) {
        chance++;
    }
    if (c->luck <= -500) {
        chance++;
    }
    if (c->luck <= -1000) {
        chance++;
    }
    if (c->luck <= -2000) {
        chance++;
    }
    if (c->luck <= -3000) {
        chance++;
    }
    if (c->luck <= -4000) {
        chance++;
    }
    if (c->luck <= -6000) {
        chance++;
    }
    if (c->luck <= -8000) {
        chance++;
    }
    if (c->luck <= -10000) {
        chance++;
    }

    if (!RANDOM(chance)) // something there?
    {
        tmp = RANDOM(30) + level * 30;
        tmp = find[tmp];

        // create it and give it to player (unless it's the monster, then have it attack)
        Item found = Item::create(tmp);
        if (found->flags & IF_TAKE) // takeable object?
        {
            c.take(found);
            c.log(0, "You've found a %s!\n", found->reference);
        } else // no? then it's an object which creates a monster
        {
            found.drop_at(x, y);
            fx_add_effect(FX_ITEMANIM, 16, found.nr(), found.data(0), 0);
        }
    }
    return 1;
}
