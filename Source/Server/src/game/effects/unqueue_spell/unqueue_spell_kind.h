/*
 * UnqueueSpellKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_UNQUEUE_SPELL_UNQUEUE_SPELL_KIND_H
#define OPENMERC_EFFECTS_UNQUEUE_SPELL_UNQUEUE_SPELL_KIND_H

#include "game/effects/effect_kind.h"

class UnqueueSpellKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "RQUEUE";
    }
};

#endif
