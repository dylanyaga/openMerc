/*
 * PentagramKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_PENTAGRAM_PENTAGRAM_KIND_H
#define OPENMERC_ITEMS_KINDS_PENTAGRAM_PENTAGRAM_KIND_H

#include "game/items/kinds/item_kind.h"

/* pentagram (pentagram quest) (item_pentagram.cpp) */
class PentagramKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

#endif
