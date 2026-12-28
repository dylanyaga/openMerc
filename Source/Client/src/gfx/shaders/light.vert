// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The part of the light map each source reaches; the first one, the sun, reaches all of it. No vertices are given.
#extension GL_GOOGLE_include_directive : require
#include "../fx_bits.h"
layout(set = 1, binding = 0) uniform Lights {
    vec4 at[LIGHTS_MOST];
    vec4 colour[LIGHTS_MOST];
} lights;
layout(location = 0) out vec2 v_tile;
layout(location = 1) flat out int v_light;

void main()
{
    const vec2 corners[6] = vec2[](vec2(0, 0), vec2(1, 0), vec2(0, 1), vec2(1, 0), vec2(1, 1), vec2(0, 1));
    vec2 c = corners[gl_VertexIndex];
    vec4 at = lights.at[gl_InstanceIndex];
    v_light = gl_InstanceIndex;
    v_tile = gl_InstanceIndex == 0 ? c * LIGHT_TILES : at.xy + (c * 2.0 - 1.0) * LIGHT_REACH(lights.colour[gl_InstanceIndex].w);
    gl_Position = vec4(v_tile.x / LIGHT_TILES * 2.0 - 1.0, 1.0 - v_tile.y / LIGHT_TILES * 2.0, 0.0, 1.0);
}
