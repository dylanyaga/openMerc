// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The shadow of a thing on the ground. The thing is its picture, standing on v_foot (tiles of the window) and turned
// to the light, or a fence; for each point of the ground: where does the line from it to the light go through the picture?
#extension GL_GOOGLE_include_directive : require
#define FRAME_AT set = 3, binding = 0
#include "common.glsl"
#include "light.glsl"
#include "light_map.glsl"
layout(location = 0) flat in vec2 v_base; // the picture's pixel that stands on the foot
layout(location = 1) flat in vec2 v_foot;
layout(location = 2) flat in int v_light;
layout(location = 3) flat in int v_layer;
layout(location = 5) flat in ivec3 v_wall; // the side of a wall it falls on (shadow.vert), z = 0: the ground
layout(location = 4) flat in int v_fence; // FENCE_*: it does not turn, it stands along a line of the ground
layout(set = 2, binding = 0) uniform sampler2DArray tex;
layout(location = 0) out vec4 out_shade; // what is left of the light there

// how much of the picture is there, over a patch of so many pixels
float cover(vec2 px, float blur)
{
    vec2 size = vec2(textureSize(tex, 0).xy);
    float sum = 0.0;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            vec2 at = px + vec2(float(i), float(j)) * blur;
            if (at.x >= 0.0 && at.y >= 0.0 && at.x < size.x && at.y < size.y) {
                sum += texelFetch(tex, ivec3(ivec2(at), v_layer), 0).a * (i == 0 ? 2.0 : 1.0) * (j == 0 ? 2.0 : 1.0);
            }
        }
    }
    return sum / 16.0;
}

// The point of a thing that turns to the light, between p and light `at`: the picture's pixel, how blurred it is seen,
// how far from the thing p is. False: there is none.
bool on_thing(vec2 p, float z, vec4 at, out vec2 px, out float blur, out float behind)
{
    vec2 to = v_light == 0 ? at.xy : at.xy - v_foot;
    float far = v_light == 0 ? 1.0 : max(length(to), 0.05);
    vec2 away = -to / max(length(to), 0.05);
    vec2 aside = vec2(-away.y, away.x);
    if (aside.x + aside.y < 0.0) {
        aside = -aside; // the picture's left stays on the left
    }
    float across = dot(p - v_foot, aside), height;
    behind = dot(p - v_foot, away);
    if (v_light == 0) {
        height = z + behind * at.z;
        blur = behind * 1.1;
    } else {
        height = z + (at.z - z) * behind / (behind + far);
        across *= far / (behind + far);
        blur = 5.0 * behind / (behind + far);
    }
    px = v_base + vec2(across * TILE_WIDE, -height * TILE_HIGH);
    return behind >= 0.0;
}

// The same of one line of a fence, `sides` of it. It is flat and stands along x or y of the map, so the pixel is the one
// that is seen there.
bool on_fence(int sides, vec2 p, float z, vec4 at, out vec2 px, out float blur, out float behind)
{
    bool along_x = (sides & (FENCE_NORTH | FENCE_SOUTH)) != 0;
    vec2 to = v_light == 0 ? at.xy : at.xy - p;
    float over = along_x ? to.y : to.x, there = along_x ? v_foot.y - p.y : v_foot.x - p.x;
    float part = there / (abs(over) < 1e-4 ? 1e-4 : over); // of the way to the light
    vec2 hit = p + to * part - v_foot;
    float along = along_x ? hit.x : hit.y;
    behind = length(to) * part;
    blur = v_light == 0 ? behind * 1.1 : 5.0 * part;
    px = v_base + vec2(along * 16.0, (along_x ? 8.0 : -8.0) * along - (z + part * (v_light == 0 ? at.z : at.z - z)) * TILE_HIGH);
    bool low_side = (sides & (FENCE_NORTH | FENCE_WEST)) != 0, high_side = (sides & (FENCE_SOUTH | FENCE_EAST)) != 0;
    float end = low_side && high_side ? FENCE_STRAIGHT : FENCE_CORNER;
    return part >= 0.0 && (v_light == 0 || part < 1.0) && along >= (low_side ? -end : -0.05) &&
           along <= (high_side ? end : 0.05);
}

float taken_by(vec2 px, float blur, float behind)
{
    return cover(px, blur) * (1.0 - smoothstep(SHADOW_REACH * 0.7, SHADOW_REACH, behind));
}

void main()
{
    out_shade = vec4(1.0);
    vec2 pixel = pixel_of_canvas(gl_FragCoord.xy);
    vec2 p = tile_of_pixel(pixel) - g.world;
    float z = 0.0, turned = 1.0; // (how much of the light falls on what is dark there)
    vec4 at = lights.at[v_light];
    if (v_wall.z != 0) { // the point of the wall that is seen here (light_on_thing in sprite.frag)
        vec2 corner = vec2(v_wall.xy);
        vec2 from = floor(pixel - pixel_of_tile(corner + vec2(1.0, 0.0) + g.world)) + 0.5;
        if (from.y > -floor(abs(from.x) * 0.5)) { // under the wall's lower edge, which goes down a pixel every two
            return;
        }
        float along = clamp(abs(from.x) / 16.0, 0.0, 1.0);
        z = max(-from.y - abs(from.x) * 0.5, 0.0) / TILE_HIGH;
        p = corner + (v_wall.z == 1 ? vec2(1.0 - along, -0.02) : vec2(1.02, along));
        vec2 to = v_light == 0 ? at.xy : at.xy - p;
        turned = smoothstep(0.0, 0.25, (v_wall.z == 1 ? -to.y : to.x) / max(length(to), 0.05));
    }
    vec2 px;
    float blur, behind, taken = 0.0;
    if (v_fence == 0) {
        if (on_thing(p, z, at, px, blur, behind)) {
            taken = taken_by(px, blur, behind);
        }
    } else {
        const int lines[2] = int[](FENCE_NORTH | FENCE_SOUTH, FENCE_WEST | FENCE_EAST);
        for (int k = 0; k < 2; k++) { // (a corner has both, on a wall; on the ground each is a shadow of its own)
            int sides = v_fence & lines[k];
            if (sides != 0 && on_fence(sides, p, z, at, px, blur, behind)) {
                taken = max(taken, taken_by(px, blur, behind));
            }
        }
    }
    taken *= turned;
    if (taken <= 0.0) {
        return;
    }
    vec3 all = light_on_ground(on_the_floor(p));
    vec3 of_this = lights.colour[v_light].rgb * falloff(v_light, p) * gets_there_once(v_light, p, 0.0) *
                   beside_the_sun(v_light, p);
    // (darker than it is by the numbers, or it is lost where many lamps shine; never darker than where no light is)
    vec3 lit = lit_by(all);
    vec3 left = pow(lit_by(max(all - of_this * taken, 0.0)) / lit, vec3(1.7));
    out_shade = vec4(max(left, min(brightness(15.0) / lit, 1.0)), 1.0);
}
