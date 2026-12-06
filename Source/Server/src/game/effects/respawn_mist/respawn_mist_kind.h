/*
 * RespawnMistKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_RESPAWN_MIST_RESPAWN_MIST_KIND_H
#define OPENMERC_EFFECTS_RESPAWN_MIST_RESPAWN_MIST_KIND_H

#include "game/effects/effect_kind.h"

class RespawnMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "RSMIST";
    }
};

#endif
