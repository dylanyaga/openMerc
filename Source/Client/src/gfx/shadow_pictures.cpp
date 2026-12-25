/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Where the shadows can lie: see shadow_pictures.h. */
#include "core/compat.h"
#include "gfx/shadow_pictures.h"
#include <algorithm>
#include <cmath>
#include "gfx/fx_bits.h"

namespace {

constexpr float REACH = (float)SHADOW_REACH;

/* how long the shadow of what is so high is, in tiles, from a light that is so far away */
float length(float high, float far, int n, const float (&at)[4])
{
    return n ? (at[2] > high + 0.1f ? far * high / (at[2] - high) : REACH) : high / at[2];
}

/* over where it stands, in tiles */
float height_of(const Texture &t, const Caster &thing)
{
    return (float)(t.h - 8 + thing.stand_y - t.shape.top) / 19.6f;
}

} // namespace

ShadowPictures::Point ShadowPictures::standing(const Caster &thing, Foot foot, Foot origin)
{
    const float ax = (float)(foot.x + thing.stand_x - origin.x), ay = (float)(foot.y + thing.stand_y - origin.y);

    return {ax / 32.0f + ay / 16.0f + 0.5f, ax / 32.0f - ay / 16.0f + 0.5f};
}

void ShadowPictures::on_wall(const Texture &t, const Caster &thing, Foot foot, Foot origin, int n, const WallSide &wall)
{
    const Point at = standing(thing, foot, origin);
    /* the middle of the wall's lower edge */
    const float x = (float)(16 * (wall.x + wall.y) + origin.x), y = (float)(8 * (wall.x - wall.y) + origin.y);
    QuadBatch::Vertex c[4];

    for (int k = 0; k < 4; k++) {
        const float side = (k & 1 ? 16.0f : 0.0f) - (wall.to_x ? 0.0f : 16.0f);

        c[k] = {x + side,
                y - std::abs(side) / 2 + (k < 2 ? -(float)wall.high - 1 : 1.0f), /* (its edges are stairs of pixels) */
                (float)(t.w / 2 + thing.stand_x),
                (float)(t.h - 8 + thing.stand_y),
                (unsigned char)thing.fence,
                (unsigned char)wall.x,
                (unsigned char)wall.y,
                (unsigned char)(wall.to_x ? 2 : 1),
                (unsigned)n,
                0,
                at.x,
                at.y};
        frame_.zoomed(&c[k].x, &c[k].y);
    }
    if (frame_.beside(c)) {
        return;
    }
    const Blend blend = frame_.blend;

    frame_.program = Program::WallShadows;
    frame_.blend = Blend::Multiply;
    frame_.corners(t, c);
    frame_.program = Program::Sprites;
    frame_.blend = blend;
}

void ShadowPictures::on_ground(const Texture &t, const Caster &thing, Foot foot, Foot origin, int n,
                               const float (&at)[4])
{
    const Point stands = standing(thing, foot, origin);
    Point corner[4];

    if (!thing.fence) {
        of_thing(t, thing, stands, n, at, corner);
        draw(t, thing, stands, origin, n, 0, corner);
        return;
    }
    for (const int line : {FENCE_NORTH | FENCE_SOUTH, FENCE_WEST | FENCE_EAST}) {
        if (const int sides = thing.fence & line) {
            of_fence(t, thing, stands, n, at, sides, corner);
            draw(t, thing, stands, origin, n, sides, corner);
        }
    }
}

/* from its foot away from the light, as long as the thing is high against the light, and wider the nearer the light is */
void ShadowPictures::of_thing(const Texture &t, const Caster &thing, Point foot, int n, const float (&at)[4],
                              Point (&corner)[4])
{
    const SpriteShape &s = t.shape;
    const float tx = n ? at[0] - foot.x : at[0], ty = n ? at[1] - foot.y : at[1];
    const float far = std::max(0.05f, std::hypot(tx, ty)), dx = -tx / far, dy = -ty / far;
    const int middle = t.w / 2 + thing.stand_x;
    const float wide = (float)std::max(s.right + 1 - middle, middle - s.left) / 22.6f + 0.1f;
    const float reach = std::min(length(height_of(t, thing), far, n, at) * 1.15f + 0.2f, REACH);
    const float wide_end = n ? std::min(wide * (reach + far) / far, wide + reach) : wide + reach * 0.06f;

    for (int k = 0; k < 4; k++) {
        const float along = k < 2 ? 0.0f : reach, side = (k & 1 ? 1.0f : -1.0f) * (k < 2 ? wide : wide_end);

        corner[k] = {foot.x + dx * along - dy * side, foot.y + dy * along + dx * side};
    }
}

/* from the line it stands on away from the light */
void ShadowPictures::of_fence(const Texture &t, const Caster &thing, Point foot, int n, const float (&at)[4], int sides,
                              Point (&corner)[4])
{
    const float high = height_of(t, thing);
    /* a corner goes to its tile's sides; a straight one as far as its picture does (a sign is wider than its posts) */
    const float half = (sides & (sides - 1)) ? 0.8f : 0.5f, before = 0.1f; /* (a soft edge goes over the line's ends) */
    const float from = sides & (FENCE_NORTH | FENCE_WEST) ? -half - before : -before;
    const float to = sides & (FENCE_SOUTH | FENCE_EAST) ? half + before : before;
    const bool along_x = sides & (FENCE_NORTH | FENCE_SOUTH);

    for (int k = 0; k < 4; k++) {
        const float a = k & 1 ? to : from;
        const Point p = {foot.x + (along_x ? a : 0), foot.y + (along_x ? 0 : a)};
        const float dx = n ? p.x - at[0] : -at[0], dy = n ? p.y - at[1] : -at[1];
        const float far = std::max(0.05f, std::hypot(dx, dy));
        const float out = k < 2 ? 0.0f : std::min(length(high, far, n, at) * 1.1f + 0.1f, REACH) / far;

        corner[k] = {p.x + dx * out, p.y + dy * out};
    }
}

void ShadowPictures::draw(const Texture &t, const Caster &thing, Point foot, Foot origin, int n, int fence,
                          const Point (&corner)[4])
{
    const float base_x = (float)(t.w / 2 + thing.stand_x), base_y = (float)(t.h - 8 + thing.stand_y);
    QuadBatch::Vertex c[4];

    for (int k = 0; k < 4; k++) {
        const float x = corner[k].x, y = corner[k].y;

        c[k] = {16.0f * (x + y - 1.0f) + (float)origin.x,
                8.0f * (x - y) + (float)origin.y - 8.0f,
                base_x,
                base_y,
                (unsigned char)fence,
                0,
                0,
                0,
                (unsigned)n,
                0,
                foot.x,
                foot.y};
        ground_.zoomed(&c[k].x, &c[k].y);
    }
    if (ground_.beside(c)) {
        return;
    }
    ground_.program = Program::Shadows;
    ground_.blend = Blend::Darker;
    ground_.corners(t, c);
}
