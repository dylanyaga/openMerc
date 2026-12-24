// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// a textured, tinted quad corner: pos in canvas pixels, origin top left
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 col;
layout(location = 3) in uint fx;
layout(location = 4) in vec2 stand;
layout(location = 5) in int layer;
layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_col;
layout(location = 2) flat out uint v_fx;
layout(location = 3) flat out vec2 v_stand;
layout(location = 4) flat out int v_layer;
layout(set = 1, binding = 0) uniform Canvas { vec2 size; } canvas;

void main()
{
    v_uv = uv;
    v_col = col;
    v_fx = fx;
    v_stand = stand;
    v_layer = layer;
    gl_Position = vec4(pos.x / canvas.size.x * 2.0 - 1.0, 1.0 - pos.y / canvas.size.y * 2.0, 0.0, 1.0);
}
