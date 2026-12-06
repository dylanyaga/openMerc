/*
 * KillUndeadKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_KILL_UNDEAD_KILL_UNDEAD_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_KILL_UNDEAD_KILL_UNDEAD_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* staff of kill undead (item_shrines.cpp) */
class KillUndeadKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
