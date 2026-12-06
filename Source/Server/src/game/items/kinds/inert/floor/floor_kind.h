/*
 * FloorKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_FLOOR_FLOOR_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_FLOOR_FLOOR_KIND_H

#include "game/items/kinds/inert/inert_kind.h"

/* stepped on: step_off does nothing unless the kind overrides it */
class FloorKind : public InertKind {
  public:
    void step_off(Character c, Item it) const override;
};

#endif
