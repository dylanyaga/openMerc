/*
 * TombRiseKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_TOMB_RISE_TOMB_RISE_KIND_H
#define OPENMERC_EFFECTS_TOMB_RISE_TOMB_RISE_KIND_H

#include "game/effects/effect_kind.h"

class TombRiseKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "TSTONE";
    }
};

#endif
