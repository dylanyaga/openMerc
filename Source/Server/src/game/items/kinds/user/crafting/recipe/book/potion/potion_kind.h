/*
 * PotionKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_POTION_POTION_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_POTION_POTION_KIND_H

#include "game/items/kinds/user/crafting/recipe/book/book_kind.h"

/* flasks and potions: mixing, the potion book's pairs */
class PotionKind : public BookKind {
  protected:
    const RecipeBook &book() const override;
};

#endif
