/*
 * ArenaGateKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_ARENA_GATE_ARENA_GATE_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_ARENA_GATE_ARENA_GATE_KIND_H

#include "game/items/kinds/inert/floor/floor_kind.h"

/* arena portal (item_step.cpp) */
class ArenaGateKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

#endif
