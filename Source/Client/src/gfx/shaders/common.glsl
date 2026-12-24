// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// What all the shaders share: the frame's numbers, the effect words, the light, the tiles' grid and the noise.
// FRAME_AT: where the stage has its uniform block.
#include "../fx_bits.h"

// GpuRenderer::ShaderFrame
layout(FRAME_AT) uniform Frame {
    vec2 world;     // the map position of the window's first tile
    vec2 ground;    // canvas pixel (at zoom 1) + ground = world pixel
    vec2 cloud;     // how far the wind has carried the clouds
    vec2 zoom_at;   // the world is zoomed about this canvas point
    float zoom;
    float time;     // seconds
    float gamma;    // the brightness, 5000 = as it is
    float falloff;  // how fast it gets dark with the light levels
    float slant;    // the wind: how a falling drop leans,
    float lean;     // which way it pushes on the screen, -1..1,
    float force;    // and how strong it is, 0..1
    float unused;
} g;

// how bright a light level is: 0 = full light, 15 = the dark
float brightness(float level)
{
    return level > 0.0 ? g.falloff / (level * level + g.falloff) : 1.0;
}

// ---- the world's pixels (the sprites' at zoom 1) and its tiles ----

vec2 pixel_of_tile(vec2 tile)
{
    return vec2(16.0 * (tile.x + tile.y), 8.0 * (tile.x - tile.y));
}

// and back and forth to the canvas, which may show the world zoomed
vec2 pixel_of_canvas(vec2 at)
{
    return g.zoom_at + (at - g.zoom_at) / g.zoom + g.ground;
}

vec2 canvas_of_pixel(vec2 pixel)
{
    return g.zoom_at + (pixel - g.ground - g.zoom_at) * g.zoom;
}

vec2 tile_of_pixel(vec2 pixel)
{
    return vec2(pixel.x / 16.0 + pixel.y / 8.0, pixel.x / 16.0 - pixel.y / 8.0) * 0.5;
}

// ---- noise ----

// An integer hash of the cell (PCG): the same cell always gives the same value. The sin() hash this replaces lost
// its precision on big arguments (the noise lies on the world, so they are in the hundreds): a lattice point could
// get a different value from each of the cells around it, which showed as straight jumps along the cell borders.
uint pcg(uint v)
{
    uint s = v * 747796405u + 2891336289u;
    uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
    return (w >> 22u) ^ w;
}

float hash(vec2 p)
{
    ivec2 q = ivec2(floor(p));
    uint h = pcg(uint(q.x) + pcg(uint(q.y)));
    return float(h >> 8u) / 16777216.0;
}
