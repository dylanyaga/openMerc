/*
 * TombKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_TOMB_TOMB_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_TOMB_TOMB_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* tombstone holding a dead player's items (item_create.cpp) */
class TombKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
