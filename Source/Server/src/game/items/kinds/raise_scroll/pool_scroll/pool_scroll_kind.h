/*
 * PoolScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_POOL_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_POOL_SCROLL_POOL_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/raise_scroll_kind.h"

/* raises a pool (hitpoints, endurance, mana) by the scroll's amount, paying
   its raise cost into the reader's experience (item_magic.cpp) */
class PoolScrollKind : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const final;
    /* the pool's name in the texts */
    virtual const char *pool_name() const = 0;
    /* the pool (game/stat.h) */
    virtual const Stat &stat() const = 0;
};

#endif
