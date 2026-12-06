/*
 * GoodMagicKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_MAGIC_GOOD_MAGIC_GOOD_MAGIC_KIND_H
#define OPENMERC_EFFECTS_MAGIC_GOOD_MAGIC_GOOD_MAGIC_KIND_H

#include "game/effects/magic/magic_kind.h"

/* FX_GOODMAGIC: good magic */
class GoodMagicKind final : public MagicKind {
  public:
    const char *name() const override
    {
        return "GMAGIC";
    }

  private:
    unsigned long long gfx() const override
    {
        return MF_GFX_GMAGIC;
    }
    int shift() const override
    {
        return 48;
    }
};

#endif
