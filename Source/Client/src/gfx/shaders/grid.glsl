// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// A weather's grid of tiles (`tex`, layer 0, a pixel per tile): green how much of it there is, red the shelter (1 = it
// does not reach the tile), alpha the light level, blue (the fog's) the light level blurred over about three tiles.

vec2 grid_size()
{
    return vec2(textureSize(tex, 0).xy);
}

vec4 grid(vec2 t)
{
    return texelFetch(tex, ivec3(clamp(t, vec2(0.0), grid_size() - 1.0), 0), 0);
}

// The grid between the tiles' middles. soft: in smooth steps, so that there are no creases along the tiles' borders.
vec4 grid_between(vec2 at, bool soft)
{
    vec2 i = floor(at - 0.5);
    vec2 f = fract(at - 0.5);
    if (soft) {
        f = f * f * (3.0 - 2.0 * f);
    }
    return mix(mix(grid(i), grid(i + vec2(1.0, 0.0)), f.x),
               mix(grid(i + vec2(0.0, 1.0)), grid(i + vec2(1.0, 1.0)), f.x), f.y);
}

// how much of it a tile's shelter lets through: cut in a narrow smooth step at the tile's edge
float reaches(vec4 here)
{
    return 1.0 - smoothstep(0.35, 0.65, here.r);
}

float light(vec4 here)
{
    return brightness(here.a * 15.0);
}
