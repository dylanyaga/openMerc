/*
 * GraveKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_GRAVE_GRAVE_KIND_H
#define OPENMERC_ITEMS_KINDS_GRAVE_GRAVE_KIND_H

#include "game/items/kinds/item_kind.h"

/* grave (item_spawn.cpp) */
class GraveKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
