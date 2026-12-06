/*
 * MineWallKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_MINE_WALL_MINE_WALL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_MINE_WALL_MINE_WALL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* mine wall (item_mines.cpp) */
class MineWallKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
