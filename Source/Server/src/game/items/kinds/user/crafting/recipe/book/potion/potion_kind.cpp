/*
 * PotionKind (game/items/kinds/user/crafting/recipe/book/potion/potion_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/recipe/book/potion/potion_kind.h"
#include "app/game.h"

const RecipeBook &PotionKind::book() const
{
    return game().recipes.potion;
}
