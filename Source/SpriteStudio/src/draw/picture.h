/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* One picture of a figure, as the game's characters look: drawn much too large by the processor, made small on a
   black ground (that is where their dark rim comes from) and cut to hard edges. */
#ifndef FIGURES_PICTURE_H
#define FIGURES_PICTURE_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "figure/figure.h"
#include "figure/surface.h"

inline constexpr int PICTURE_SIZE = 64; /* pixels to each side, as every character of the game */

struct Picture {
    std::array<uint8_t, PICTURE_SIZE * PICTURE_SIZE * 4> rgba{}; /* rows from the top; alpha is 0 or 255 */
    int lost = 0; /* pixels of the figure that lie outside, where it is cut off (only those near the picture) */

    const uint8_t *at(int x, int y) const
    {
        return &rgba[(size_t)(y * PICTURE_SIZE + x) * 4];
    }
    bool solid(int x, int y) const
    {
        return at(x, y)[3] != 0;
    }
    /* whether they look the same */
    bool operator==(const Picture &o) const
    {
        return rgba == o.rgba;
    }
};

/* From where and in which light a figure is seen. */
struct View {
    /* degrees the eye looks down. Measured: the points of the swords go round flat ellipses in the game's standing and
       turning pictures (19 to 23 in five characters), flatter than its tiles are. */
    double elevation = 22;
    double ground = 57; /* the picture's row the middle of the tile is in */
    /* where it comes from: right, up, towards the eye. Found with the figure by fits to two of the game's characters,
       which agreed: level, from where the eye is. */
    Vec3 light{-0.08, -0.48, 1};
    double cut = 0.42; /* a pixel is solid from this much of it covered */
    int fine = 5;      /* the large drawing has this many dots along each pixel */
};

/* where a point of a figure is in the picture: x and y in pixels from the top left, z towards the eye.
   `yaw`: 0 looks to the right of the screen, 90 away from the eye. */
struct Eye {
    Eye(const View &view, double yaw);
    Vec3 direction(const Vec3 &v) const; /* right, up, towards the eye */
    Vec3 place(const Vec3 &v) const;

  private:
    Turn turn;
    double sine, cosine, ground;
};

Picture draw_figure(const Figure &figure, const Pose &pose, double yaw, const View &view = {});
/* the same for a surface already made (figure_surface), which is worth it for more than one look at a pose */
Picture draw_surface(const Surface &surface, const std::vector<Material> &materials, double yaw, const View &view = {});

/* writes the picture as a PNG; false with err */
bool save_png(const Picture &picture, const std::string &path, std::string &err);

#endif
