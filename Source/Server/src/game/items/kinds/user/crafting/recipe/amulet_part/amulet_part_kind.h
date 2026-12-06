/*
 * AmuletPartKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_AMULET_PART_AMULET_PART_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_AMULET_PART_AMULET_PART_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* part of an amulet (item_crafting.cpp) */
class AmuletPartKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
