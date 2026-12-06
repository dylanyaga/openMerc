/*
 * RespawnTimerKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_RESPAWN_TIMER_RESPAWN_TIMER_KIND_H
#define OPENMERC_EFFECTS_RESPAWN_TIMER_RESPAWN_TIMER_KIND_H

#include "game/effects/effect_kind.h"

class RespawnTimerKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "RSPAWN";
    }
    /* where and what: "(x,y t=template)" */
    void list_details(Effect fx, char *buf, int size) const override;
};

#endif
