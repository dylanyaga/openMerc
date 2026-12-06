/*
 * EndScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_END_SCROLL_END_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_END_SCROLL_END_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h"

/* scroll of endurance (item_magic.cpp) */
class EndScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Endurance";
    }
    const Stat &stat() const override;
};

#endif
