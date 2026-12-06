/*
 * GrolmKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_STATUE_GROLM_GROLM_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_STATUE_GROLM_GROLM_KIND_H

#include "game/items/kinds/user/statue/statue_kind.h"

/* statuette of Grolm (item_spawn.cpp) */
class GrolmKind final : public StatueKind {
  protected:
    int creature() const override
    {
        return CT_STATUE_GROLM;
    }
    const char *creature_name() const override
    {
        return "Grolm";
    }
};

#endif
