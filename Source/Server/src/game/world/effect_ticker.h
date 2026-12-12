/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * EffectTicker (game().effect_ticker): the effects' tick
 * (Game::tick_world): every active effect runs the EffectKind of its type
 * (effect_kind.h, in the chain's order), and globals()->effect_cnt
 * counts the effects in use.
 */
#ifndef OPENMERC_EFFECT_TICKER_H
#define OPENMERC_EFFECT_TICKER_H

class EffectTicker {
  public:
    void tick(void);
};

#endif
