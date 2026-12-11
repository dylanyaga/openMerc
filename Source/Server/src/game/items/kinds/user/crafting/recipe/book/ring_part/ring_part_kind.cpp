/*
 * RingPartKind (game/items/kinds/user/crafting/recipe/book/ring_part/ring_part_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/recipe/book/ring_part/ring_part_kind.h"
#include "app/game.h"
#include "app/game_log.h"

const RecipeBook &RingPartKind::book() const
{
    return game().recipes.ring;
}

/* nothing (or money) in the hand: a piece of gold or silver turns into a
   plain ring */
int RingPartKind::alone(Character c, Item it) const
{
    if (on_ground(c, it)) {
        return 0;
    }

    int r = look_up(c, game().recipes.polish, it->temp, 0);
    if (!r) {
        return 0;
    }

    chlog(c.nr(), "Polished %s", it->name);
    make(c, it, Item(), r);

    return 1;
}
