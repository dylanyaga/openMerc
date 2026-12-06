/*
 * Lab8KeyKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_LAB8_KEY_LAB8_KEY_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_LAB8_KEY_LAB8_KEY_KIND_H

#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"

/* lab 8 key parts (item_crafting.cpp) */
class Lab8KeyKind : public RecipeKind {
  protected:
    int alone(Character c, Item it) const override;
    int result(Character c, Item it, Item held) const override;
};

#endif
