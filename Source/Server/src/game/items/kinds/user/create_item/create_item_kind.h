/*
 * CreateItemKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CREATE_ITEM_CREATE_ITEM_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CREATE_ITEM_CREATE_ITEM_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* chests, flowers, the personal chest, the silver candle: hand out an item (item_create.cpp) */
class CreateItemKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
