/*
 * SeyanDoorKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_DOOR_SEYAN_DOOR_SEYAN_DOOR_KIND_H
#define OPENMERC_ITEMS_KINDS_DOOR_SEYAN_DOOR_SEYAN_DOOR_KIND_H

#include "game/items/kinds/door/door_kind.h"

/* Seyan'du door (item_doors.cpp) */
class SeyanDoorKind : public DoorKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
