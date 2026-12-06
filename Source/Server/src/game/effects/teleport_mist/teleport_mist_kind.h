/*
 * TeleportMistKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_TELEPORT_MIST_TELEPORT_MIST_KIND_H
#define OPENMERC_EFFECTS_TELEPORT_MIST_TELEPORT_MIST_KIND_H

#include "game/effects/effect_kind.h"

class TeleportMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "TRMIST";
    }
};

#endif
