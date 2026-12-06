/*
 * MagicKind (game/effects/effect_kind.h).
 */
#ifndef OPENMERC_EFFECTS_MAGIC_MAGIC_KIND_H
#define OPENMERC_EFFECTS_MAGIC_MAGIC_KIND_H

#include "game/effects/effect_kind.h"

/* a magic sparkle on a tile: 8 frames, each shown through the tile's flag bits */
class MagicKind : public EffectKind {
  public:
    void tick(Effect fx) const final;

  protected:
    ~MagicKind() = default;
    /* the tile flag that shows it */
    virtual unsigned long long gfx() const = 0;
    /* where the frame number sits in the tile's flags */
    virtual int shift() const = 0;
};

#endif
