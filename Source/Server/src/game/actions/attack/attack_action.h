/*
 * AttackAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_ATTACK_ATTACK_ACTION_H
#define OPENMERC_ACTIONS_ATTACK_ATTACK_ACTION_H

#include "game/actions/action.h"

/* the actions (act.cpp) */
class AttackAction final : public Action {
  public:
    constexpr AttackAction(int code_nr, int with_surround) : code(code_nr), surround(with_surround)
    {}
    void start(Character cn) const override;
    void finish(Character cn) const override;

  private:
    int code;
    int surround; /* 1: also hits those attacking it from the sides */
};

#endif
