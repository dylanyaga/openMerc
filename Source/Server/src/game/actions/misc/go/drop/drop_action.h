/*
 * DropAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_GO_DROP_DROP_ACTION_H
#define OPENMERC_ACTIONS_MISC_GO_DROP_DROP_ACTION_H

#include "game/actions/misc/go/go_action.h"

class DropAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_DROP;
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
};

#endif
