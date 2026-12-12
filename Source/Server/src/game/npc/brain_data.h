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
 * Views of the special NPC brains' data slots (struct character's data[];
 * the slot names SR_, MALTE_ and CA_ are in core/chardata.h): one class
 * per brain with a getter and a setter per slot (StunrunData(npc).state(),
 * StunrunData(npc).set_state(v)), used by the brain's own file. A new
 * slot gets its name in chardata.h and its getter/setter here.
 */
#ifndef OPENMERC_BRAIN_DATA_H
#define OPENMERC_BRAIN_DATA_H

#include "core/entity/character.h"
#include "core/chardata.h"

/* stunrun.cpp (Grolmy, template 498; also read by god_creatures.cpp) */
class StunrunData {
  public:
    constexpr explicit StunrunData(Character h) : h_(h)
    {}
    /* 0-19: whom we saw last turn */
    int seen(int i) const
    {
        return h_->data[SR_SEEN1ST + i];
    }
    void set_seen(int i, int v) const
    {
        h_->data[SR_SEEN1ST + i] = v;
    }
    /* the last one who attacked us */
    int attacker() const
    {
        return h_->data[SR_ATTACKER];
    }
    void set_attacker(int v) const
    {
        h_->data[SR_ATTACKER] = v;
    }
    /* timer for SR_ATTACKER */
    int attacktime() const
    {
        return h_->data[SR_ATTACKTIME];
    }
    void set_attacktime(int v) const
    {
        h_->data[SR_ATTACKTIME] = v;
    }
    /* 0 at home, 1 moving towards the entry, 2 moving home */
    int state() const
    {
        return h_->data[SR_STATE];
    }
    void set_state(int v) const
    {
        h_->data[SR_STATE] = v;
    }
    /* timer for staying at home (state 0) */
    int hometime() const
    {
        return h_->data[SR_HOMETIME];
    }
    void set_hometime(int v) const
    {
        h_->data[SR_HOMETIME] = v;
    }
    /* timer for moving slowly */
    int slowtime() const
    {
        return h_->data[SR_SLOWTIME];
    }
    void set_slowtime(int v) const
    {
        h_->data[SR_SLOWTIME] = v;
    }
    /* 30-34: group members attacked last turn */
    int hurt(int i) const
    {
        return h_->data[SR_HURT1ST + i];
    }
    void set_hurt(int i, int v) const
    {
        h_->data[SR_HURT1ST + i] = v;
    }
    /* 35-39: timers for SR_HURT1ST */
    int hurttime(int i) const
    {
        return h_->data[SR_HURTTIME1ST + i];
    }
    void set_hurttime(int i, int v) const
    {
        h_->data[SR_HURTTIME1ST + i] = v;
    }
    /* number of runs survived */
    int runs() const
    {
        return h_->data[SR_RUNS];
    }
    void set_runs(int v) const
    {
        h_->data[SR_RUNS] = v;
    }
    /* 50-69: timers for SR_SEEN1ST */
    int seentime(int i) const
    {
        return h_->data[SR_SEENTIME1ST + i];
    }
    void set_seentime(int i, int v) const
    {
        h_->data[SR_SEENTIME1ST + i] = v;
    }

  private:
    Character h_;
};

/* npc_malte.cpp */
class MalteData {
  public:
    constexpr explicit MalteData(Character h) : h_(h)
    {}
    /* the player who saved us */
    int saver() const
    {
        return h_->data[MALTE_SAVER];
    }
    void set_saver(int v) const
    {
        h_->data[MALTE_SAVER] = v;
    }
    int state() const
    {
        return h_->data[MALTE_STATE];
    }
    void set_state(int v) const
    {
        h_->data[MALTE_STATE] = v;
    }
    /* tick the next state starts */
    int timer() const
    {
        return h_->data[MALTE_TIMER];
    }
    void set_timer(int v) const
    {
        h_->data[MALTE_TIMER] = v;
    }

  private:
    Character h_;
};

/* cityattack.cpp */
class CityAttackData {
  public:
    constexpr explicit CityAttackData(Character h) : h_(h)
    {}
    int state() const
    {
        return h_->data[CA_STATE];
    }
    void set_state(int v) const
    {
        h_->data[CA_STATE] = v;
    }
    /* failed movetos */
    int failedmoves() const
    {
        return h_->data[CA_FAILEDMOVES];
    }
    void set_failedmoves(int v) const
    {
        h_->data[CA_FAILEDMOVES] = v;
    }

  private:
    Character h_;
};
#endif
