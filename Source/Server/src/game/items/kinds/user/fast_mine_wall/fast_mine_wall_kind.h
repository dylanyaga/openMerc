/*
 * FastMineWallKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_FAST_MINE_WALL_FAST_MINE_WALL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_FAST_MINE_WALL_FAST_MINE_WALL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* mine wall, fast (item_mines.cpp) */
class FastMineWallKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
