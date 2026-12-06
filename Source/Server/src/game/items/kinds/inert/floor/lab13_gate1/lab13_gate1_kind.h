/*
 * Lab13Gate1Kind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_LAB13_GATE1_LAB13_GATE1_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_LAB13_GATE1_LAB13_GATE1_KIND_H

#include "game/items/kinds/inert/floor/floor_kind.h"

/* magic gate 1 in lab 13 (item_step.cpp) */
class Lab13Gate1Kind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

#endif
