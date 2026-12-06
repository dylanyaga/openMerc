/*
 * MagicPortalKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_MAGIC_PORTAL_MAGIC_PORTAL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_MAGIC_PORTAL_MAGIC_PORTAL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* magic portals out of the labyrinth (item_teleport.cpp) */
class MagicPortalKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

#endif
