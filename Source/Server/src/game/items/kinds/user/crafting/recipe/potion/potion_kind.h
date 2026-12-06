/*
 * PotionKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_POTION_POTION_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_POTION_POTION_KIND_H

#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"

/* flasks and potions: mixing (item_potions.cpp) */
class PotionKind : public RecipeKind {
  protected:
    int result(Character c, Item it, Item held) const override;
};

#endif
