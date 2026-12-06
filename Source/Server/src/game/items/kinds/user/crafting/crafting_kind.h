/*
 * CraftingKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_CRAFTING_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_CRAFTING_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* an item used with another one in the hand to make something: with nothing
   (or money) in the hand it is alone(); carried, it is craft() with what the
   hand holds; on the ground it refuses */
class CraftingKind : public UserKind {
  protected:
    int use_by(Character c, Item it) const final;
    /* it used with an empty hand: "What do you want to do with it?" unless
       the kind says otherwise */
    virtual int alone(Character c, Item it) const;
    /* it, carried, used with held in the hand */
    virtual int craft(Character c, Item it, Item held) const = 0;
    /* true (and c is told) when it lies on the ground */
    static bool on_ground(Character c, Item it);
};

#endif
