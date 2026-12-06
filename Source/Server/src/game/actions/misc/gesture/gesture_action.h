/*
 * GestureAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GESTURE_GESTURE_ACTION_H
#define OPENMERC_ACTIONS_MISC_GESTURE_GESTURE_ACTION_H

#include "game/actions/misc/misc_action.h"

/* an NPC order to make a gesture: squared up to a straight facing first
   (npc/driver_generic.cpp) */
class GestureAction : public MiscAction {
  public:
    void follow(Character cn) const final;

  protected:
    virtual void gesture(Character cn) const = 0;
};

#endif
