/*
 * The animation motions: a character's status is the frame it shows. 0-7
 * is idle (by direction, every tick); every frame from 16 to 191 belongs
 * to one Motion (a walk, a turn, a misc action, each by direction). On
 * each tick its speed allows, the character moves on a frame (act(),
 * act.cpp); at the motion's last frame its end() happens (the step onto
 * the next tile, the new facing, the misc action's finish) and the
 * character thinks of what to do next. The frame numbers are sent to the
 * client, so they never change.
 *
 * Motions are stateless objects, one per frame range, built with their
 * frames and what their end needs (game/motions/motion.cpp lists them).
 * One class per file, each in its own folder inside its parent's (walk/,
 * turn/, misc/).
 */
#ifndef OPENMERC_MOTIONS_MOTION_H
#define OPENMERC_MOTIONS_MOTION_H

class Character;
class WalkMotion;
class TurnMotion;

class Motion {
  public:
    constexpr int first() const
    {
        return first_;
    }
    constexpr int last() const
    {
        return last_;
    }
    /* at the last frame */
    virtual void end(Character c) const = 0;

  protected:
    constexpr Motion(int first, int last) : first_(first), last_(last)
    {}
    ~Motion() = default;

  private:
    int first_, last_;
};

/* the motion frame belongs to; nullptr for idle or no motion */
const Motion *motion_at(int frame);

/* the walk in direction dir (DX_); nullptr for no direction */
const WalkMotion *walk_motion(int dir);

/* the turn from one facing to the one beside it; nullptr if they are not
   one eighth apart */
const TurnMotion *turn_motion(int from, int to);

#endif
