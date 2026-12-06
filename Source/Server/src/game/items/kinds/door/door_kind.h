/*
 * DoorKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_DOOR_DOOR_KIND_H
#define OPENMERC_ITEMS_KINDS_DOOR_DOOR_KIND_H

#include "game/items/kinds/item_kind.h"

/* doors, also invisible ones (item_doors.cpp) */
class DoorKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
