/*
 * RingPartKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_RING_PART_RING_PART_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CRAFTING_RECIPE_BOOK_RING_PART_RING_PART_KIND_H

#include "game/items/kinds/user/crafting/recipe/book/book_kind.h"

/* gold/silver ring and pieces: build a ring from the ring book, polish one from the polish book */
class RingPartKind : public BookKind {
  protected:
    /* nothing (or money) in the hand: polishing a piece of gold or silver */
    int alone(Character c, Item it) const override;
    const RecipeBook &book() const override;
};

#endif
