/*
 * ShrineKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_SHRINE_SHRINE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_SHRINE_SHRINE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* shrine (item_shrines.cpp) */
class ShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
