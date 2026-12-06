/*
 * GoAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GO_GO_ACTION_H
#define OPENMERC_ACTIONS_MISC_GO_GO_ACTION_H

#include "game/actions/misc/misc_action.h"

/* an NPC order that walks to its target and does it there
   (npc/driver_generic.cpp): done or failed ends the order */
class GoAction : public MiscAction {
  public:
    void follow(Character cn) const final;

  protected:
    /* one step with its targets (misc_target1/2): -1 failed, 0 on its way, 1 done */
    virtual int go(Character cn, int target1, int target2) const = 0;
    /* the order goes on after a result (using a mine wall: keep digging) */
    virtual bool keeps_at_it(int target1, int target2) const
    {
        return false;
    }
};

#endif
