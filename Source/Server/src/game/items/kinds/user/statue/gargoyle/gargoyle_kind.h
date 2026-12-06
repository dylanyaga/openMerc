/*
 * GargoyleKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_STATUE_GARGOYLE_GARGOYLE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_STATUE_GARGOYLE_GARGOYLE_KIND_H

#include "game/items/kinds/user/statue/statue_kind.h"

/* statuette of gargoyle (item_spawn.cpp) */
class GargoyleKind final : public StatueKind {
  protected:
    int creature() const override
    {
        return CT_STATUE_GARGOYLE;
    }
    const char *creature_name() const override
    {
        return "Gargoyle";
    }
};

#endif
