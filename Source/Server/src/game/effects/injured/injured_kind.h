/*
 * InjuredKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_INJURED_INJURED_KIND_H
#define OPENMERC_EFFECTS_INJURED_INJURED_KIND_H

#include "game/effects/effect_kind.h"

class InjuredKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "REMINJ";
    }
};

#endif
