/*
 * RingPartKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_RING_PART_RING_PART_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_RING_PART_RING_PART_KIND_H

#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"

/* gold/silver ring and pieces: build a ring (item_crafting.cpp) */
class RingPartKind : public RecipeKind {
  protected:
    int alone(Character c, Item it) const override;
    int result(Character c, Item it, Item held) const override;
};

#endif
