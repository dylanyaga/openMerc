/*
 * WalkMotion (game/motions/motion.h): a walk in one direction (8 frames
 * straight, 12 diagonal); at its end the character steps onto the next
 * tile (dx, dy).
 */
#ifndef OPENMERC_MOTIONS_WALK_WALK_MOTION_H
#define OPENMERC_MOTIONS_WALK_WALK_MOTION_H

#include "game/motions/motion.h"

class WalkMotion final : public Motion {
  public:
    constexpr WalkMotion(int first, int last, int dir, int dx, int dy)
        : Motion(first, last), dir_(dir), dx_(dx), dy_(dy)
    {}
    constexpr int dir() const
    {
        return dir_;
    }
    constexpr int dx() const
    {
        return dx_;
    }
    constexpr int dy() const
    {
        return dy_;
    }
    /* onto the next tile (was plr_move_up ...) */
    void end(Character c) const override;

  private:
    int dir_, dx_, dy_;
};

#endif
