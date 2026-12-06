/*
 * TeleportScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_TELEPORT_SCROLL_TELEPORT_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_TELEPORT_SCROLL_TELEPORT_SCROLL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* tavern scroll etc. (item_teleport.cpp) */
class TeleportScrollKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

#endif
