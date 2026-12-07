/*
 * TurnMotion (game/motions/motion.h): the last eighth of a turn (4
 * frames); at its end the character faces its new direction (a longer
 * turn is several of these, Character::act_turn_step()).
 */
#ifndef OPENMERC_MOTIONS_TURN_TURN_MOTION_H
#define OPENMERC_MOTIONS_TURN_TURN_MOTION_H

#include "game/motions/motion.h"

class TurnMotion final : public Motion {
  public:
    constexpr TurnMotion(int first, int last, int dir) : Motion(first, last), dir_(dir)
    {}
    /* the new facing (was plr_turn_up ...) */
    void end(Character c) const override;

  private:
    int dir_;
};

#endif
