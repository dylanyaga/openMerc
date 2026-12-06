/*
 * LockpickKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_LOCKPICK_LOCKPICK_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_LOCKPICK_LOCKPICK_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* lock pick (used on a door) (item_doors.cpp) */
class LockpickKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
