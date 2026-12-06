/*
 * BowAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GESTURE_BOW_BOW_ACTION_H
#define OPENMERC_ACTIONS_MISC_GESTURE_BOW_BOW_ACTION_H

#include "game/actions/misc/gesture/gesture_action.h"

class BowAction final : public GestureAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_BOW;
    }
    void gesture(Character cn) const override;
};

#endif
