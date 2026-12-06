/*
 * TrashCanKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_TRASH_CAN_TRASH_CAN_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_TRASH_CAN_TRASH_CAN_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* trash can (item_create.cpp) */
class TrashCanKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
