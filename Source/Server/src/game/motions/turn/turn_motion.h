/*
 * TurnMotion (game/motions/motion.h): one eighth of a turn (4 frames),
 * from one facing to the one beside it; at its end the character faces
 * the new direction (a longer turn is several of these,
 * Character::act_turn_step()).
 */
#ifndef OPENMERC_MOTIONS_TURN_TURN_MOTION_H
#define OPENMERC_MOTIONS_TURN_TURN_MOTION_H

#include "game/motions/motion.h"

class TurnMotion final : public Motion {
  public:
    constexpr TurnMotion(int first, int last, int from, int to) : Motion(first, last), from_(from), to_(to)
    {}
    constexpr int from() const
    {
        return from_;
    }
    constexpr int to() const
    {
        return to_;
    }
    /* the new facing (was plr_turn_up ...) */
    void end(Character c) const override;

  private:
    int from_, to_;
};

#endif
