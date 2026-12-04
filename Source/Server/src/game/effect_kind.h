/*
 * What each effect type (FX_* in effects.h) does every tick (effect_kind.cpp):
 * every type has an EffectKind, a stateless object whose tick() runs the
 * effect once. EffectTicker::tick() (game().effect_ticker) runs, for every active effect, the kind of
 * each entry of effect_chain whose type matches, in the chain's order.
 * Adding an effect type: write its kind in effect_kind.cpp and add it to
 * the chain (the position only matters if a kind changes an effect's type).
 */
#ifndef OPENMERC_EFFECT_KIND_H
#define OPENMERC_EFFECT_KIND_H

#include "core/entity/character.h"

class Effect;

class EffectKind {
  public:
    virtual void tick(Effect fx) const = 0;

  protected:
    ~EffectKind() = default;
};

struct EffectChainEntry {
    int type; /* FX_* */
    const EffectKind *kind;
};

extern const EffectChainEntry effect_chain[];
extern const int effect_chain_len;

/* (from the old funcs.h) */
int fx_add_effect(int type, int duration, int d1, int d2, int d3);

/* (character.h) */
inline void Character::show_effect(int type) const
{
    fx_add_effect(type, 0, rec().x, rec().y, 0);
}

#endif
