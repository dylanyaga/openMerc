/*
 * LabyrinthKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_LABYRINTH_LABYRINTH_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_LABYRINTH_LABYRINTH_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* portal into the labyrinth (item_teleport.cpp) */
class LabyrinthKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
