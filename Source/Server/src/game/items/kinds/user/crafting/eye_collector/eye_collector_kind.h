/*
 * EyeCollectorKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_EYE_COLLECTOR_EYE_COLLECTOR_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_EYE_COLLECTOR_EYE_COLLECTOR_KIND_H

#include "game/items/kinds/user/crafting/crafting_kind.h"

/* ratling / greenling eye collector (item_crafting.cpp, item_look.cpp) */
class EyeCollectorKind : public CraftingKind {
  public:
    void look(Character c, Item it) const override;

  protected:
    int craft(Character c, Item it, Item held) const override;
};

#endif
