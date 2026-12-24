// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// What the fragment shaders of the quads share: what sprite.vert hands them, the quad's picture and the brightness.
#define FRAME_AT set = 3, binding = 0
#include "common.glsl"

layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 3) flat in vec2 v_stand;
layout(location = 4) flat in int v_layer;
#include "output.glsl"
layout(set = 2, binding = 0) uniform sampler2DArray tex; // pictures of one size; v_layer is the quad's
layout(set = 2, binding = 1) uniform sampler2D stands;

// ---- the quad's picture ----

vec2 picture_size()
{
    return vec2(textureSize(tex, 0).xy);
}

vec4 picture(vec2 uv) // (it repeats past its edges)
{
    return texture(tex, vec3(uv, float(v_layer)));
}

#include "noise.glsl"
