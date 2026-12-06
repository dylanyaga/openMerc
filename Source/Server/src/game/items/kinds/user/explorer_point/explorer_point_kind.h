/*
 * ExplorerPointKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_EXPLORER_POINT_EXPLORER_POINT_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_EXPLORER_POINT_EXPLORER_POINT_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* explorer points (item_teleport.cpp) */
class ExplorerPointKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    /* says when it's too early in the viewer's career for it (item_look.cpp) */
    void describe_more(Character viewer, Item it) const override;
};

#endif
