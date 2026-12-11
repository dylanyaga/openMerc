/*
 * AmuletPartKind (game/items/kinds/user/crafting/recipe/book/amulet_part/amulet_part_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/recipe/book/amulet_part/amulet_part_kind.h"
#include "app/game.h"

const RecipeBook &AmuletPartKind::book() const
{
    return game().recipes.amulet;
}

/* nothing (or money) in the hand */
int AmuletPartKind::alone(Character c, Item) const
{
    c.log(1, "Nothing happens.\n");
    return 0;
}
