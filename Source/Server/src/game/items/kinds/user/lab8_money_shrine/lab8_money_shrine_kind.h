/*
 * Lab8MoneyShrineKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_LAB8_MONEY_SHRINE_LAB8_MONEY_SHRINE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_LAB8_MONEY_SHRINE_LAB8_MONEY_SHRINE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* lab 8 shrine for the portal (offer money) (item_shrines.cpp) */
class Lab8MoneyShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
