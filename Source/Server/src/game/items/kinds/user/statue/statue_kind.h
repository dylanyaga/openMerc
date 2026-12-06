/*
 * StatueKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_STATUE_STATUE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_STATUE_STATUE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* a statuette that, used by whoever carries it, calls up a creature to
   follow and guard them for 15 minutes; the statuette is used up
   (item_spawn.cpp) */
class StatueKind : public UserKind {
  public:
    int use_by(Character c, Item it) const final;

  protected:
    /* the creature's template */
    virtual int creature() const = 0;
    /* its name, in "The <name> could not materialize." */
    virtual const char *creature_name() const = 0;
};

#endif
