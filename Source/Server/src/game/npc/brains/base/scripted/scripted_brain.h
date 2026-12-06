/*
 * ScriptedBrain: a brain whose low() is a state script.
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_SCRIPTED_SCRIPTED_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_SCRIPTED_SCRIPTED_BRAIN_H

#include "game/npc/brains/base/brain_base.h"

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
