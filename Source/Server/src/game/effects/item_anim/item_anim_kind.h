/*
 * ItemAnimKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_ITEM_ANIM_ITEM_ANIM_KIND_H
#define OPENMERC_EFFECTS_ITEM_ANIM_ITEM_ANIM_KIND_H

#include "game/effects/effect_kind.h"

class ItemAnimKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "MCREAT";
    }
};

#endif
