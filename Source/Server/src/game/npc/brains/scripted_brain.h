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
 * ScriptedBrain: a brain whose low() is a state script.
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_SCRIPTED_SCRIPTED_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_SCRIPTED_SCRIPTED_BRAIN_H

#include "game/npc/brains/brain_base.h"

/* a brain whose low() is a script: when ready, the step of its state; a done step moves to the next state */
class ScriptedBrain : public BrainBase {
  public:
    void low(Npc npc) const final;

  protected:
    ~ScriptedBrain() = default;
    /* whether the next step may run now */
    virtual bool ready(Npc) const
    {
        return true;
    }
    virtual int state(Npc npc) const = 0;
    virtual void set_state(Npc npc, int state) const = 0;
    /* the step of this state; true: done, on to the next state */
    virtual bool step(Npc npc, int state) const = 0;
};

#endif
