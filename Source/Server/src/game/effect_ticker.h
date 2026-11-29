/*
 * EffectTicker (game().effect_ticker): the effects' tick
 * (Game::tick_world): every active effect runs the EffectKind of its type
 * (effect_kind.h, in the chain's order), and world.globals->effect_cnt
 * counts the effects in use.
 */
#ifndef OPENMERC_EFFECT_TICKER_H
#define OPENMERC_EFFECT_TICKER_H

class EffectTicker {
  public:
    void tick(void);
};

#endif
