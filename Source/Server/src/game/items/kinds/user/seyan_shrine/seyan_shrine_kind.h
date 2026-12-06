/*
 * SeyanShrineKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_SEYAN_SHRINE_SEYAN_SHRINE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_SEYAN_SHRINE_SEYAN_SHRINE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* the Seyan'du shrines (item_shrines.cpp) */
class SeyanShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
