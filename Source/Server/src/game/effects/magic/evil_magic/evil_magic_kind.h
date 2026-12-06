/*
 * EvilMagicKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_MAGIC_EVIL_MAGIC_EVIL_MAGIC_KIND_H
#define OPENMERC_EFFECTS_MAGIC_EVIL_MAGIC_EVIL_MAGIC_KIND_H

#include "game/effects/magic/magic_kind.h"

/* FX_EVILMAGIC: evil magic */
class EvilMagicKind final : public MagicKind {
  public:
    const char *name() const override
    {
        return "IMAGIC";
    }

  private:
    unsigned long long gfx() const override
    {
        return MF_GFX_EMAGIC;
    }
    int shift() const override
    {
        return 45;
    }
};

#endif
