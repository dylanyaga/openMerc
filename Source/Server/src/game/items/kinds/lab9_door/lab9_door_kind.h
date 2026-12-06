/*
 * Lab9DoorKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_LAB9_DOOR_LAB9_DOOR_KIND_H
#define OPENMERC_ITEMS_KINDS_LAB9_DOOR_LAB9_DOOR_KIND_H

#include "game/items/kinds/item_kind.h"

/* lab 9 one-way doors (lab9.cpp) */
class Lab9DoorKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
