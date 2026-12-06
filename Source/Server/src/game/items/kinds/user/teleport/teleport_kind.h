/*
 * TeleportKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_TELEPORT_TELEPORT_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_TELEPORT_TELEPORT_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* portals, ladders, doors that move you (item_teleport.cpp) */
class TeleportKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

#endif
