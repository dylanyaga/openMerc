/*
 * CrystalKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_CRYSTAL_CRYSTAL_KIND_H
#define OPENMERC_ITEMS_KINDS_CRYSTAL_CRYSTAL_KIND_H

#include "game/items/kinds/item_kind.h"

/* green crystal (item_spawn.cpp) */
class CrystalKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
