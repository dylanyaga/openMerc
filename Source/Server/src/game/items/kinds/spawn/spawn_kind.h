/*
 * SpawnKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_SPAWN_SPAWN_KIND_H
#define OPENMERC_ITEMS_KINDS_SPAWN_SPAWN_KIND_H

#include "game/items/kinds/item_kind.h"

/* huge skull, golden candle: spawn NPCs (item_spawn.cpp) */
class SpawnKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
