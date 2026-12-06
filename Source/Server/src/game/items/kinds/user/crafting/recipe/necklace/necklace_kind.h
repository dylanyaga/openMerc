/*
 * NecklaceKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_NECKLACE_NECKLACE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_NECKLACE_NECKLACE_KIND_H

#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"

/* leather necklace + lizard's teeth (item_crafting.cpp) */
class NecklaceKind : public RecipeKind {
  protected:
    int result(Character c, Item it, Item held) const override;
};

#endif
