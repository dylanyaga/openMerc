/*
 * UseAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GO_USE_USE_ACTION_H
#define OPENMERC_ACTIONS_MISC_GO_USE_USE_ACTION_H

#include "game/actions/misc/go/go_action.h"

class UseAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_USE;
    }
    bool simple_first() const override
    {
        return false;
    }
    bool needs_flee() const override
    {
        return true;
    }
    int go(Character cn, int x, int y) const override;
    bool keeps_at_it(int x, int y) const override;
};

#endif
