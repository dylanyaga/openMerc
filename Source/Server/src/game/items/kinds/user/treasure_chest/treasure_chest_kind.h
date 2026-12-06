/*
 * TreasureChestKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_TREASURE_CHEST_TREASURE_CHEST_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_TREASURE_CHEST_TREASURE_CHEST_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* treasure chests (item_create.cpp) */
class TreasureChestKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
