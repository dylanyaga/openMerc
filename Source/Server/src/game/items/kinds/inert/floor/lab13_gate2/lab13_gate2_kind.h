/*
 * Lab13Gate2Kind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_LAB13_GATE2_LAB13_GATE2_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_LAB13_GATE2_LAB13_GATE2_KIND_H

#include "game/items/kinds/inert/floor/floor_kind.h"

/* magic gate 2 in lab 13, clan pentagram (item_step.cpp) */
class Lab13Gate2Kind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

#endif
