/*
 * The crafting recipes (game/world/recipes.h).
 */
#include "game/world/recipes.h"

const RecipeBook::Row *RecipeBook::find(int base, int ingredient) const
{
    for (const Row &r : rows) {
        if (r.base == base && r.ingredient == ingredient) {
            return &r;
        }
    }
    return nullptr;
}

std::vector<Recipes::Named> Recipes::books()
{
    return {{"potion", &potion}, {"ring", &ring}, {"polish", &polish}, {"amulet", &amulet}};
}
