/*
 * AttribScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_ATTRIB_SCROLL_ATTRIB_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_ATTRIB_SCROLL_ATTRIB_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/raise_scroll_kind.h"

/* raises an attribute by one (item_magic.cpp) */
class AttribScrollKind final : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const override;
};

#endif
