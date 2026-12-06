/*
 * SkullKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_SKULL_SKULL_KIND_H
#define OPENMERC_ITEMS_KINDS_SKULL_SKULL_KIND_H

#include "game/items/kinds/item_kind.h"

/* skulls (mine respawn) (item_spawn.cpp) */
class SkullKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
