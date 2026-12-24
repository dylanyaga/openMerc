// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// The place whose weather this pixel shows, in tiles of the grid: where the thing seen here stands, which may be well in
// front of the ground it hides (a wall's top covers the ground behind the house), else the ground itself.
bool standing = false; // something stands here
vec2 place(vec2 ground)
{
    vec4 s = texelFetch(stands, ivec2(gl_FragCoord.xy), 0);
    if (s.a < 0.5) {
        return ground;
    }
    standing = true;
    return tile_of_pixel(s.xy + g.ground - vec2(0.0, 8.0)) - g.world; // the middle of its tile
}

// A drop, a flake or an ember belongs to a point on the ground (y in world pixels): what stands nearer to the viewer
// than that hides it. near_y = the middle of the tile of the thing seen here.
float near_y(vec2 at)
{
    return standing ? pixel_of_tile(at + g.world).y : -1e9;
}
