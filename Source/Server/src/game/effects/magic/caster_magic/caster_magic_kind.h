/*
 * CasterMagicKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_MAGIC_CASTER_MAGIC_CASTER_MAGIC_KIND_H
#define OPENMERC_EFFECTS_MAGIC_CASTER_MAGIC_CASTER_MAGIC_KIND_H

#include "game/effects/magic/magic_kind.h"

/* FX_CASTERMAGIC: caster magic */
class CasterMagicKind final : public MagicKind {
  public:
    const char *name() const override
    {
        return "CMAGIC";
    }

  private:
    unsigned long long gfx() const override
    {
        return MF_GFX_CMAGIC;
    }
    int shift() const override
    {
        return 51;
    }
};

#endif
