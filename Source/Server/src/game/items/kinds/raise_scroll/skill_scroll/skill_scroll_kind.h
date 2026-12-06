/*
 * SkillScrollKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_RAISE_SCROLL_SKILL_SCROLL_SKILL_SCROLL_KIND_H
#define OPENMERC_ITEMS_KINDS_RAISE_SCROLL_SKILL_SCROLL_SKILL_SCROLL_KIND_H

#include "game/items/kinds/raise_scroll/raise_scroll_kind.h"

/* raises a skill, or teaches it (item_magic.cpp) */
class SkillScrollKind final : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const override;
};

#endif
