/*
 * PrisonerKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_PRISONER_PRISONER_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_PRISONER_PRISONER_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* prisoner: creates an NPC (item_spawn.cpp) */
class PrisonerKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
