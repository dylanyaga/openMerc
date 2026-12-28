// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// What one source adds to the light map: its light, where nothing is in the way.
#extension GL_GOOGLE_include_directive : require
#define FRAME_AT set = 3, binding = 0
#include "common.glsl"
#include "light.glsl"
layout(location = 0) in vec2 v_tile;
layout(location = 1) flat in int v_light;
layout(location = 0) out vec4 out_light;
layout(location = 1) out vec4 out_from;

void main()
{
    vec4 here = tile_at(ivec2(floor(v_tile)));
    float z = here.g * HEIGHT_UNIT; // on top of what fills the tile
    // (none on a room nobody sees into: the side of a wall that looks there would be bright)
    float part = (what_is(here) & TILE_HIDDEN) != 0 ? 0.0 : falloff(v_light, v_tile);
    if (part > 0.0) {
        part *= gets_there(v_light, v_tile, z);
        if (v_light != 0 && part > 0.0 && day() > 0.0) {
            part *= beside_the_sun(v_light, v_tile, gets_there(0, v_tile, z));
        }
    }
    vec4 light = lights.colour[v_light] * part;
    // (the sun is far away: for this so many tiles are far enough)
    vec3 to = v_light == 0 ? lights.at[0].xyz * 8.0 : vec3(lights.at[v_light].xy - v_tile, lights.at[v_light].z);
    out_light = vec4(light.rgb, 1.0);
    out_from = vec4(to.xy * light.w, light.w, to.z * light.w);
    if (v_light == 0) {
        out_light.rgb += ambient_at(v_tile);
    }
}
