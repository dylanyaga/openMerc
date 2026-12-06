/*
 * StoneSwordKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_STONE_SWORD_STONE_SWORD_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_STONE_SWORD_STONE_SWORD_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* the stone with the sword (item_crafting.cpp) */
class StoneSwordKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
