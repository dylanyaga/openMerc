/*
 * StonePileKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_STONE_PILE_STONE_PILE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_STONE_PILE_STONE_PILE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* stone pile (item_create.cpp) */
class StonePileKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
