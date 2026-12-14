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
 * The crafting recipes: what two items make together (game().recipes).
 * They are content: the TOML files in content/recipes/ (storage/content.cpp), loaded
 * into world.db's recipe tables (storage/db/recipes_db.h), from there into
 * this at start-up. The recipe item kinds read them
 * (game/items/kinds/crafting.cpp).
 *
 * A book is one kind of craft: rows of (base, ingredient) -> result, where
 * the base is the item used and the ingredient the one in the hand (0 =
 * nothing in the hand), or a refusal with its text instead of a result;
 * and what the user is told when no row fits (miss, empty = nothing).
 * Numbers are item template numbers.
 */
#ifndef OPENMERC_RECIPES_H
#define OPENMERC_RECIPES_H

#include "Common/recipe_data.h" /* RecipeBook and Recipes */

#endif
