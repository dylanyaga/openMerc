/*
 * ManaScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_MANA_SCROLL_MANA_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_MANA_SCROLL_MANA_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h"

/* scroll of mana (item_magic.cpp) */
class ManaScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Mana";
    }
    const Stat &stat() const override;
};

#endif
