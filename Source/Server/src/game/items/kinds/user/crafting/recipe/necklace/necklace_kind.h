/*
 * NecklaceKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_NECKLACE_NECKLACE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_NECKLACE_NECKLACE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* leather necklace + lizard's teeth (item_crafting.cpp) */
class NecklaceKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
