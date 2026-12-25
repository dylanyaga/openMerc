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
 * Where the shadows of what stands in the light can lie: a quad on the ground
 * for a thing and for each of the lines a fence is made of, and a side of a
 * wall it goes up. Which points of it are dark is asked in shadow.frag. No GPU
 * is needed here.
 */
#ifndef OPENMERC_SHADOW_PICTURES_H
#define OPENMERC_SHADOW_PICTURES_H

#include "gfx/quad_batch.h"

class ShadowPictures {
  public:
    /* a side of a wall that fills its tile: the one that looks to +x of the map or the one to -y */
    struct WallSide {
        int x, y; /* the tile of the window */
        bool to_x;
        int high; /* pixels */
    };

    /* ground: what is drawn before the world; frame: the frame's own quads, for the walls' */
    ShadowPictures(QuadBatch &ground, QuadBatch &frame) : ground_(ground), frame_(frame)
    {}
    /* the sprite t stands at the foot; origin: the foot of the window's tile 0, 0; n, at: the light as the shaders have
       it (light.glsl; 0 is the sun) */
    void on_ground(const Texture &t, const Caster &thing, Foot foot, Foot origin, int n, const float (&at)[4]);
    void on_wall(const Texture &t, const Caster &thing, Foot foot, Foot origin, int n, const WallSide &wall);

  private:
    /* on the ground, in the window's tiles with their fractions */
    struct Point {
        float x, y;
    };
    static Point standing(const Caster &thing, Foot foot, Foot origin);
    void of_thing(const Texture &t, const Caster &thing, Point foot, int n, const float (&at)[4], Point (&corner)[4]);
    void of_fence(const Texture &t, const Caster &thing, Point foot, int n, const float (&at)[4], int sides,
                  Point (&corner)[4]);
    void draw(const Texture &t, const Caster &thing, Point foot, Foot origin, int n, int fence,
              const Point (&corner)[4]);

    QuadBatch &ground_, &frame_;
};

#endif
