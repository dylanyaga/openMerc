/*
 * SkillAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_SKILL_SKILL_ACTION_H
#define OPENMERC_ACTIONS_SKILL_SKILL_ACTION_H

#include "game/actions/action.h"

class SkillAction final : public Action {
  public:
    void start(Character cn) const override;
    void finish(Character cn) const override;
};

#endif
