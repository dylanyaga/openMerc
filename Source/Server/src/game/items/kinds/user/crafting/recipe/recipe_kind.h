/*
 * RecipeKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_RECIPE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_RECIPE_KIND_H

#include "game/items/kinds/user/crafting/crafting_kind.h"

/* a crafting item that, with the right one in the hand, turns both into a
   new item: the kind names the result, the rest is the same for all */
class RecipeKind : public CraftingKind {
  protected:
    int craft(Character c, Item it, Item held) const final;
    /* the template it and held make; 0 when they don't go together (the
       kind says why, if anything) */
    virtual int result(Character c, Item it, Item held) const = 0;
    /* it and held (if any) used up, the template r made and given to c */
    static void make(Character c, Item it, Item held, int r);
};

#endif
