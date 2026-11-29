/*
 * Effect: a handle on an effect record (game_world().effects, struct effect in
 * data.h; types FX_*, data slots FXD_* in effects.h). Effect 0 is "none":
 * every loop over the effects runs 1..MAXEFFECT-1. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_EFFECT_H
#define OPENMERC_ENTITY_EFFECT_H

#include "core/data.h"
#include "core/entity/ids.h"

using EffectId = EntityId<struct EffectTag, MAXEFFECT>;

class Effect {
  public:
    constexpr Effect() = default;
    constexpr explicit Effect(EffectId id) : id_(id)
    {}
    constexpr explicit Effect(int fn) : id_(fn)
    {}

    constexpr EffectId id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    }

    struct effect &rec() const
    {
        return game_world().effects[id_.value];
    }
    struct effect *operator->() const
    {
        return &game_world().effects[id_.value];
    }

    constexpr bool sane() const
    {
        return id_.sane();
    }
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool sane_used() const
    {
        return sane() && used();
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

    constexpr bool operator==(const Effect &o) const
    {
        return id_ == o.id_;
    }

  private:
    EffectId id_;
};

#endif
