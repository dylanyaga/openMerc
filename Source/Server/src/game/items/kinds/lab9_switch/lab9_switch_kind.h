/*
 * Lab9SwitchKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_LAB9_SWITCH_LAB9_SWITCH_KIND_H
#define OPENMERC_ITEMS_KINDS_LAB9_SWITCH_LAB9_SWITCH_KIND_H

#include "game/items/kinds/item_kind.h"

/* lab 9 switches (lab9.cpp) */
class Lab9SwitchKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
