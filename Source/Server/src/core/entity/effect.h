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
 * Effect: a handle on an effect record (game_world().effects, struct effect in
 * data.h; types FX_*, data slots FXD_* in effects.h). Effect 0 is "none":
 * every loop over the effects runs 1..MAXEFFECT-1. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_EFFECT_H
#define OPENMERC_ENTITY_EFFECT_H

#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/handle.h"
#include "core/entity/ranges.h"

using EffectId = EntityId<struct EffectTag, MAXEFFECT>;

class Effect : public Handle<Effect, EffectId, struct effect> {
  public:
    using Handle::Handle;
    static auto &table()
    {
        return game_world().effects;
    }
    /* every one in use, from 1 in index order (core/entity/ranges.h) */
    static UsedRange<Effect, MAXEFFECT> all()
    {
        return {};
    }

    int type() const
    {
        return rec().type;
    } /* FX_ */
    unsigned int data(int slot) const
    {
        return rec().data[slot];
    } /* FXD_ names */
    void set_data(int slot, unsigned int v) const
    {
        rec().data[slot] = v;
    }
};

#endif
