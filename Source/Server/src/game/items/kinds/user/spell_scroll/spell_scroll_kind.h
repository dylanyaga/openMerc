/*
 * SpellScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_SPELL_SCROLL_SPELL_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_SPELL_SCROLL_SPELL_SCROLL_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* bless of Skua etc.: cast a spell (item_look.cpp, item_magic.cpp) */
class SpellScrollKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    void look(Character c, Item it) const override;
};

#endif
