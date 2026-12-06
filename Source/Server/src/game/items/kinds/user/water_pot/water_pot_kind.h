/*
 * WaterPotKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_WATER_POT_WATER_POT_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_WATER_POT_WATER_POT_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* water pot (item_create.cpp) */
class WaterPotKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
