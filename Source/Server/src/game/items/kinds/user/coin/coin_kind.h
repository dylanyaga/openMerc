/*
 * CoinKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_COIN_COIN_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_COIN_COIN_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* Black Stronghold coin parts (rotate) (item_doors.cpp) */
class CoinKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
