/*
 * ShrineOfChangeKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_SHRINE_OF_CHANGE_SHRINE_OF_CHANGE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_SHRINE_OF_CHANGE_SHRINE_OF_CHANGE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* shrine of change (item_shrines.cpp) */
class ShrineOfChangeKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
