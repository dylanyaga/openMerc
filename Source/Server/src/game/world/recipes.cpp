/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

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
