/*
 * SoulstoneKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_SOULSTONE_SOULSTONE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_SOULSTONE_SOULSTONE_KIND_H

#include "game/items/kinds/user/crafting/crafting_kind.h"

/* soulstones (item_soulstone.cpp) */
class SoulstoneKind : public CraftingKind {
  protected:
    int alone(Character c, Item it) const override;
    int craft(Character c, Item it, Item held) const override;
};

#endif
