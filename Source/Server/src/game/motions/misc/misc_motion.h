/*
 * MiscMotion (game/motions/motion.h): a misc action towards the tile in
 * front (8 frames, by facing); at its end the action in status2 finishes
 * (Action::finish(), game/actions/action.h).
 */
#ifndef OPENMERC_MOTIONS_MISC_MISC_MOTION_H
#define OPENMERC_MOTIONS_MISC_MISC_MOTION_H

#include "game/motions/motion.h"

class MiscMotion final : public Motion {
  public:
    constexpr MiscMotion(int first, int last) : Motion(first, last)
    {}
    /* the action's finish; an unknown status2 is logged and fails */
    void end(Character c) const override;
};

#endif
