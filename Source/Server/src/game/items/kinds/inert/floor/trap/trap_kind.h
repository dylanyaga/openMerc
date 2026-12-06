/*
 * TrapKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_TRAP_TRAP_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_TRAP_TRAP_KIND_H

#include "game/items/kinds/inert/floor/floor_kind.h"

/* traps (item_step.cpp) */
class TrapKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
    void step_off(Character c, Item it) const override;
};

#endif
