/*
 * FloorPortalKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_FLOOR_PORTAL_FLOOR_PORTAL_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_FLOOR_PORTAL_FLOOR_PORTAL_KIND_H

#include "game/items/kinds/inert/floor/floor_kind.h"

/* floor trap portals (item_step.cpp); only stepped on: using one does
   nothing (it is highlighted as a hint) */
class FloorPortalKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

#endif
