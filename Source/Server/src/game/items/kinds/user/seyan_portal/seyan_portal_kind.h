/*
 * SeyanPortalKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_SEYAN_PORTAL_SEYAN_PORTAL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_SEYAN_PORTAL_SEYAN_PORTAL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* Seyan'du portal (item_teleport.cpp) */
class SeyanPortalKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
