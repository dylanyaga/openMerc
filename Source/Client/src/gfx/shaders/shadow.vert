// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The ground a thing may throw its shadow on, from one light
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 col;
layout(location = 3) in uint fx;
layout(location = 4) in vec2 stand;
layout(location = 5) in int layer;
layout(location = 0) flat out vec2 v_base;
layout(location = 1) flat out vec2 v_foot;
layout(location = 2) flat out int v_light;
layout(location = 3) flat out int v_layer;
layout(location = 4) flat out int v_fence;
layout(location = 5) flat out ivec3 v_wall; // the tile the wall fills, and its side: 1 looks to -y, 2 to +x; 0 = the ground
layout(set = 1, binding = 0) uniform Canvas { vec2 size; } canvas;

void main()
{
    v_base = uv;
    v_foot = stand;
    v_light = int(fx);
    v_layer = layer;
    v_fence = int(col.r * 255.0 + 0.5);
    v_wall = ivec3(col.gba * 255.0 + 0.5);
    gl_Position = vec4(pos.x / canvas.size.x * 2.0 - 1.0, 1.0 - pos.y / canvas.size.y * 2.0, 0.0, 1.0);
}
