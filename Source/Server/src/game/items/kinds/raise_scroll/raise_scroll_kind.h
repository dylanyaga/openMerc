/*
 * RaiseScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_RAISE_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_RAISE_SCROLL_KIND_H

#include "game/items/kinds/item_kind.h"

/* a scroll that raises something of its reader's; it is used up when it
   does (item_magic.cpp) */
class RaiseScrollKind : public ItemKind {
  public:
    int use(Character c, Item it) const final;

  protected:
    /* raises it and tells c; false: it can't (c is told why) */
    virtual bool raise(Character c, Item it) const = 0;
};

#endif
