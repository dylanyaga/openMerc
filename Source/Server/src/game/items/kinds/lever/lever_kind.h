/*
 * LeverKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_LEVER_LEVER_KIND_H
#define OPENMERC_ITEMS_KINDS_LEVER_LEVER_KIND_H

#include "game/items/kinds/item_kind.h"

/* levers (and a picture) (item_doors.cpp) */
class LeverKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
