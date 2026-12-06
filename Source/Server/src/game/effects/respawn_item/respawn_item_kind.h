/*
 * RespawnItemKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_RESPAWN_ITEM_RESPAWN_ITEM_KIND_H
#define OPENMERC_EFFECTS_RESPAWN_ITEM_RESPAWN_ITEM_KIND_H

#include "game/effects/effect_kind.h"

class RespawnItemKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
    const char *name() const override
    {
        return "RSOBJT";
    }
};

#endif
