/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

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
 */
#ifndef OPENMERC_MOTIONS_MOTION_H
#define OPENMERC_MOTIONS_MOTION_H

class Character;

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

/* a walk in one direction (8 frames straight, 12 diagonal); at its end the
   character steps onto the next tile (dx, dy) */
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

/* one eighth of a turn (4 frames), from one facing to the one beside it; at
   its end the character faces the new direction (a longer turn is several of
   these, Character::act_turn_step()) */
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

/* a misc action towards the tile in front (8 frames, by facing); at its end
   the action in status2 finishes (Action::finish(), game/actions/action.h) */
class MiscMotion final : public Motion {
  public:
    constexpr MiscMotion(int first, int last) : Motion(first, last)
    {}
    /* the action's finish; an unknown status2 is logged and fails */
    void end(Character c) const override;
};

/* the motion frame belongs to; nullptr for idle or no motion */
const Motion *motion_at(int frame);

/* the walk in direction dir (DX_); nullptr for no direction */
const WalkMotion *walk_motion(int dir);

/* a misc action's frames in direction dir; nullptr unless it is a straight one */
const MiscMotion *misc_motion(int dir);

/* the frame of standing still facing dir (one of the eight) */
int idle_status(int dir);

/* the turn from one facing to the one beside it; nullptr if they are not
   one eighth apart */
const TurnMotion *turn_motion(int from, int to);

#endif
