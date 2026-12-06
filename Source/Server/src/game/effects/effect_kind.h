/*
 * What each effect type (FX_* in effects.h) does every tick (effect_kind.cpp):
 * every type has an EffectKind, a stateless object whose tick() runs the
 * effect once. EffectTicker::tick() (game().effect_ticker) runs, for every active effect, the kind of
 * each entry of effect_chain whose type matches, in the chain's order.
 * One class per file, each in its own folder inside its parent's (injured/,
 * death_mist/, magic/, magic/evil_magic/, ...). Adding an effect type: its
 * kind in a new folder, an object of it and its place in effect_chain in
 * effect_kind.cpp (the position only matters if a kind changes an
 * effect's type).
 */
#ifndef OPENMERC_EFFECTS_EFFECT_KIND_H
#define OPENMERC_EFFECTS_EFFECT_KIND_H

#include "core/entity/character/character.h"

class Effect;
class Tile;

class EffectKind {
  public:
    virtual void tick(Effect fx) const = 0;
    /* its name in #effect's list (six letters) */
    virtual const char *name() const = 0;
    /* what #effect's list says after the name, into buf (size bytes); the
       default: nothing */
    virtual void list_details(Effect fx, char *buf, int size) const;

  protected:
    ~EffectKind() = default;
    /* the tile a map effect is on (FXD_X, FXD_Y) */
    static Tile fx_tile(Effect fx);
};

struct EffectChainEntry {
    int type; /* FX_* */
    const EffectKind *kind;
};

extern const EffectChainEntry effect_chain[];
extern const int effect_chain_len;

/* the kind of effect type type (its first in effect_chain); nullptr for
   an unknown type */
const EffectKind *effect_kind(int type);

/* (from the old funcs.h) */
int fx_add_effect(int type, int duration, int d1, int d2, int d3);

/* (character.h) */
inline void Character::show_effect(int type) const
{
    fx_add_effect(type, 0, rec().x, rec().y, 0);
}

#endif
