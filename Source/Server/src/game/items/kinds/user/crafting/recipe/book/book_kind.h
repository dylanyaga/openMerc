/*
 * BookKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_BOOK_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_BOOK_KIND_H

#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"

class RecipeBook;

/* a recipe whose pairs are content: the kind names its book (game/recipes.h,
   content/recipes/) */
class BookKind : public RecipeKind {
  protected:
    int result(Character c, Item it, Item held) const final;
    virtual const RecipeBook &book() const = 0;
    /* the template b's row for base and ingredient makes; 0 after telling c
       the row's refusal, or without a row the book's miss text, if any */
    static int look_up(Character c, const RecipeBook &b, int base, int ingredient);
};

#endif
