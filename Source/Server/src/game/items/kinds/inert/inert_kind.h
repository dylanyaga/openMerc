/*
 * InertKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_INERT_INERT_KIND_H
#define OPENMERC_ITEMS_KINDS_INERT_INERT_KIND_H

#include "game/items/kinds/item_kind.h"

/* a use that does nothing (returns 0): drivers that are only stepped on,
   only looked at, or not used directly */
class InertKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
