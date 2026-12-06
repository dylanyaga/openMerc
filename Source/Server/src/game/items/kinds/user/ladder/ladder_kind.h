/*
 * LadderKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_LADDER_LADDER_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_LADDER_LADDER_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* holes and ladders (item_teleport.cpp) */
class LadderKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
