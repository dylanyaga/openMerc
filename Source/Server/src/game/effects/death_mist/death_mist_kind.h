/*
 * DeathMistKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_DEATH_MIST_DEATH_MIST_KIND_H
#define OPENMERC_EFFECTS_DEATH_MIST_DEATH_MIST_KIND_H

#include "game/effects/effect_kind.h"

class DeathMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "DTMIST";
    }
};

#endif
