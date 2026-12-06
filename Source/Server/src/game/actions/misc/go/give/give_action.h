/*
 * GiveAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GO_GIVE_GIVE_ACTION_H
#define OPENMERC_ACTIONS_MISC_GO_GIVE_GIVE_ACTION_H

#include "game/actions/misc/go/go_action.h"

class GiveAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_GIVE;
    }
    int go(Character cn, int target1, int) const override;
};

#endif
