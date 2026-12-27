/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the character on the stage does: a motion, the way he looks, and which picture of it is shown now. */
#ifndef FIGURES_STAGE_H
#define FIGURES_STAGE_H

#include <iterator>
#include <vector>

#include "Common/character_codes.h"

/* what he can be asked to do */
struct StageMotion {
    enum class Kind {
        Stand,
        Walk,
        Turn,
        Act,
        InChains
    };

    const char *name; /* people have for it */
    Kind kind;
    int action = 0; /* which of them an Act is: its place in ACTION_NAMES */
};

inline constexpr StageMotion STAGE_MOTIONS[] = {
        {"Stand", StageMotion::Kind::Stand},          {"Walk", StageMotion::Kind::Walk},
        {"Turn around", StageMotion::Kind::Turn},     {"Attack", StageMotion::Kind::Act, 0},
        {"Attack around", StageMotion::Kind::Act, 2}, {"Other attack", StageMotion::Kind::Act, 3},
        {"Pick up", StageMotion::Kind::Act, 1},       {"Bow", StageMotion::Kind::Act, 4},
        {"Wave", StageMotion::Kind::Act, 5},          {"Give", StageMotion::Kind::Act, 6},
        {"Use skill", StageMotion::Kind::Act, 7},     {"In chains", StageMotion::Kind::InChains}};
inline constexpr int STAGE_MOTION_COUNT = (int)std::size(STAGE_MOTIONS);
inline constexpr int STAGE_IN_CHAINS = STAGE_MOTION_COUNT - 1; /* only who has that pose */

/* the ways to look, from left to right as a row of them reads best: from his back round to his front */
inline constexpr int STAGE_FACINGS[] = {DX_LEFTDOWN, DX_DOWN, DX_RIGHTDOWN, DX_RIGHT,
                                        DX_RIGHTUP,  DX_UP,   DX_LEFTUP,    DX_LEFT};

/* The offsets of the pictures he shows, one after the other, in this motion (its place in STAGE_MOTIONS) while he looks
   that way (DX_*). An action that has no pictures for a way between two sides is shown from the next side. */
std::vector<int> motion_pictures(int motion, int facing);

/* whether there are pictures of this motion for exactly this way */
bool has_facing(int motion, int facing);

class Stage {
  public:
    static constexpr double PICTURES_A_SECOND = 9; /* about as a character of middling speed walks in the game */

    int motion = 1;
    int facing = DX_UP; /* half towards the eye */
    bool playing = true;
    double speed = 1;

    void pass(double seconds);
    /* the picture shown now, for him or one who looks another way */
    int picture() const
    {
        return picture(facing);
    }
    int picture(int way) const;
    /* stops, and goes to the next picture (or back by -1) */
    void step(int by);

  private:
    double time = 0; /* in pictures */
};

#endif
