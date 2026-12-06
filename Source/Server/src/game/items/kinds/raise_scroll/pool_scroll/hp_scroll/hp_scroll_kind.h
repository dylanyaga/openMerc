/*
 * HpScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_HP_SCROLL_HP_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_HP_SCROLL_HP_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h"

/* scroll of hitpoints (item_magic.cpp) */
class HpScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Hitpoints";
    }
    const Stat &stat() const override;
};

#endif
