/*
 * GoldChestKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_GOLD_CHEST_GOLD_CHEST_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_GOLD_CHEST_GOLD_CHEST_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* treasure chest with gold (item_create.cpp) */
class GoldChestKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
