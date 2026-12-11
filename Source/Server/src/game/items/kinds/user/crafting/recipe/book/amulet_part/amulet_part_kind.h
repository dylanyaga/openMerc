/*
 * AmuletPartKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_AMULET_PART_AMULET_PART_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_AMULET_PART_AMULET_PART_KIND_H

#include "game/items/kinds/user/crafting/recipe/book/book_kind.h"

/* part of an amulet: the amulet book's pairs */
class AmuletPartKind : public BookKind {
  protected:
    int alone(Character c, Item it) const override;
    const RecipeBook &book() const override;
};

#endif
