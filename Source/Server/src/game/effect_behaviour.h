/*
 * What each effect type (FX_* in effects.h) does every tick (effect_behaviour.cpp):
 * effect_tick() runs, for every active effect, the handler of each entry of
 * effect_chain whose type matches, in the chain's order. Adding an effect
 * type: write its handler in effect_behaviour.cpp and add it to the chain (the
 * position only matters if a handler changes an effect's type).
 */
#ifndef OPENMERC_EFFECT_BEHAVIOUR_H
#define OPENMERC_EFFECT_BEHAVIOUR_H

struct EffectBehaviour {
    int type;            /* FX_* */
    void (*tick)(int n); /* n: the effect's world.effects[] index */
};

extern const EffectBehaviour effect_chain[];
extern const int effect_chain_len;

#endif
