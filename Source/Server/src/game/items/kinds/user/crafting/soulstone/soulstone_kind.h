/*
 * SoulstoneKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_SOULSTONE_SOULSTONE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_SOULSTONE_SOULSTONE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* soulstones (item_soulstone.cpp) */
class SoulstoneKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
