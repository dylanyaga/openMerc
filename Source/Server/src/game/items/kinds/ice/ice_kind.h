/*
 * IceKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_ICE_ICE_KIND_H
#define OPENMERC_ITEMS_KINDS_ICE_ICE_KIND_H

#include "game/items/kinds/item_kind.h"

/* the ice egg and ice cloak: they melt (their own wear texts) and, in a
   backpack, only every 4th tick; they have nothing to use, step on or look
   at (item_tick.cpp) */
class IceKind final : public ItemKind {
  public:
    const char *wear_message(int state) const override;
    bool ages_in_backpack(int clock) const override;
};

#endif
