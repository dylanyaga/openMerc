// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// One drop, ring, flake, ember or crystal, in the box falling.vert made for it.
#extension GL_GOOGLE_include_directive : require
#define FRAME_AT set = 3, binding = 0
#include "common.glsl"
#include "output.glsl"
layout(set = 2, binding = 0) uniform sampler2DArray tex;
layout(set = 2, binding = 1) uniform sampler2D stands;
#include "grid.glsl"
#include "stands.glsl"

layout(location = 0) flat in uint v_kind;
layout(location = 1) flat in vec2 v_at;
layout(location = 2) flat in float v_ground_y;
layout(location = 3) flat in vec4 v_shape;
layout(location = 4) flat in vec4 v_more;
layout(location = 5) flat in vec4 v_look;

// v_shape: how high the head of the streak is over the ground, how long its tail; pixel: from where it lands
float streak(vec2 pixel, float amount)
{
    float up = -pixel.y - v_shape.x;
    if (up < 0.0 || up > v_shape.y || abs(pixel.x + g.slant * pixel.y) >= 0.9) {
        return 0.0;
    }
    return (0.35 + 0.3 * amount) * (1.0 - 0.5 * up / v_shape.y);
}

// v_shape: its radius, how much of it is left
float ring(vec2 pixel)
{
    return (1.0 - smoothstep(0.0, 1.0, abs(length(vec2(pixel.x, pixel.y * 2.0)) - v_shape.x))) * v_shape.y * 0.7;
}

// One arm of a snow crystal along the x axis of p: from the centre out to length len, a pixel and a half wide.
float arm(vec2 p, float len)
{
    return (1.0 - smoothstep(0.3, 0.85, abs(p.y))) * (1.0 - smoothstep(len - 0.9, len, abs(p.x)));
}

// The shape of a flake at p (pixels from its centre, already turned), 0..1. kind: 0 a soft dot, 1 a six-armed star,
// 2 a branched crystal (the star with a pair of twigs on each arm), 3 a big soft puff. size is the radius in pixels.
float flake_shape(vec2 p, float kind, float size)
{
    if (kind < 0.5) {
        return 1.0 - smoothstep(size * 0.45, size, length(p));
    }
    if (kind > 2.5) {
        return (1.0 - smoothstep(size * 0.2, size, length(p))) * 0.7;
    }
    float v = 1.0 - smoothstep(0.5, 1.1, length(p)); // the middle
    for (int k = 0; k < 3; k++) {
        float an = float(k) * 1.0471976; // 60 degrees
        float c = cos(an), s = sin(an);
        vec2 q = vec2(c * p.x + s * p.y, -s * p.x + c * p.y); // p turned so that the arm lies along x
        v = max(v, arm(q, size));
        if (kind > 1.5) {
            // twigs: from 55% of the arm's length, 60 degrees off it, on both sides, on both halves of the arm
            for (int h = 0; h < 2; h++) {
                float side = h == 0 ? 1.0 : -1.0;
                vec2 o = vec2(q.x - side * size * 0.55, q.y);
                for (int t = 0; t < 2; t++) {
                    float ta = (t == 0 ? 1.0 : -1.0) * 1.0471976;
                    vec2 r = vec2(cos(ta) * o.x * side + sin(ta) * o.y, -sin(ta) * o.x * side + cos(ta) * o.y);
                    if (r.x > -0.5) {
                        v = max(v, arm(vec2(r.x - size * 0.2, r.y), size * 0.2) * step(0.0, r.x));
                    }
                }
            }
        }
    }
    return v;
}

// Small pixel-art flakes: whole pixels, never turned, 1 to 5 pixels across (the bits of each shape are row after row,
// dims its width and height). Each pixel is white or a pale blue, fixed by a hash of the pixel.
const int PIXEL_FLAKES = 16;
const uint pixel_flake_bits[16] = uint[16](1u, 15u, 186u, 170u, 341u, 495u, 38505u, 18295249u, 4353156u, 4543812u, 15587182u, 11188906u, 15255086u, 11184810u, 22506965u, 11375466u);
const int pixel_flake_dim[16] = int[16](1, 2, 3, 3, 3, 3, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5);

// The flake of shape s whose middle pixel is the one containing c, at the world pixel pw: 0 outside it.
float pixel_flake(vec2 pw, vec2 c, int s)
{
    int n = pixel_flake_dim[s];
    ivec2 g = ivec2(floor(pw) - (floor(c) - floor(float(n) * 0.5)));
    if (g.x < 0 || g.y < 0 || g.x >= n || g.y >= n) {
        return 0.0;
    }
    if (((pixel_flake_bits[s] >> uint(g.y * n + g.x)) & 1u) == 0u) {
        return 0.0;
    }
    return 0.72 + 0.28 * step(0.5, hash(vec2(g) + float(s) * 7.0));
}

// v_shape: the kind (-1: a pixel-art flake, then which), the size, the turn, how bright
float flake(vec2 at)
{
    if (v_shape.x < 0.0) {
        return pixel_flake(at, v_at, int(v_shape.y)) * v_shape.w;
    }
    vec2 p = at - v_at;
    float c = cos(v_shape.z), s = sin(v_shape.z);
    return flake_shape(vec2(c * p.x + s * p.y, -s * p.x + c * p.y), v_shape.x, v_shape.y) * v_shape.w;
}

// An ember is an odd chunk, not a drop: a bright yellow-white core, a body of orange and a short red smear behind its
// way. v_shape: the way it goes, its width, 1 = one of the big ones; v_more: two angles of its lumps, how long the smear
// is, its life so far 0..1; v_look: the flicker, the flare, how much of it is there, how far its glow reaches
vec4 ember(vec2 p)
{
    vec2 fwd = v_shape.xy;
    float w = v_shape.z, big = v_shape.w, life = v_more.w, flare = v_look.y;
    float along = -dot(p, fwd); // > 0 behind the head
    float across = dot(p, vec2(-fwd.y, fwd.x));
    // the radius wanders with the angle (two lumps of its own), a little longer along its way
    float ang = atan(along, across);
    float lump = 1.0 + 0.32 * sin(2.0 * ang + v_more.x) + 0.22 * sin(3.0 * ang + v_more.y);
    float rr = length(vec2(across, along / 1.3)) / (w * lump);
    float head = exp(-rr * rr * 1.6);
    float core = exp(-rr * rr * 7.0);
    // the smear is as wide as the ember and fades, its edges wavering
    float tail = step(0.0, along) * exp(-along / v_more.z * 2.2) *
                 exp(-(across * across) / (w * w * (0.9 + 0.4 * sin(along * 1.7 + v_more.x)))) * 0.55;
    float glow = exp(-dot(p, p) / (w * w * 14.0)) * (0.16 + 0.16 * big) +
                 exp(-dot(p, p) / (w * w * 70.0)) * (0.04 + 0.04 * big);
    glow *= 1.0 - smoothstep(0.6, 1.0, length(p) / v_look.w); // (gone where its box ends)
    float i = max(max(head, tail), glow) * v_look.x;
    // yellow-white at the core, orange through the body, deep red in the tail; it cools as it climbs
    vec3 col = mix(vec3(0.7, 0.1, 0.03),
                   mix(vec3(1.0, 0.45, 0.07), vec3(1.0, 0.93, 0.6), smoothstep(0.45, 1.0, core)),
                   smoothstep(0.08, 0.55, i));
    col = mix(col, vec3(1.0, 0.85, 0.45), flare * smoothstep(0.1, 0.5, i) * 0.8);
    i = min(1.0, i * (1.0 + 0.6 * flare));
    col = mix(col, vec3(0.55, 0.12, 0.05), smoothstep(0.5, 1.0, life) * 0.6);
    return vec4(col, clamp(i * 1.5, 0.0, 1.0) * v_look.z);
}

// v_shape: how far the flash is, how long the arms of its cross are
vec4 glint(vec2 p)
{
    float flash = v_shape.x, arm = v_shape.y;
    vec2 o = abs(floor(p));
    float a = 0.0;
    if (o.x < 0.5 && o.y < 0.5) {
        a = 0.3 + 0.7 * flash;
    } else if ((o.y < 0.5 && o.x <= arm) || (o.x < 0.5 && o.y <= arm)) {
        a = flash * (1.0 - (max(o.x, o.y) - 1.0) / (arm + 1.0)) * 0.8;
    }
    return vec4(mix(vec3(0.72, 0.86, 1.0), vec3(1.0), flash), a);
}

void main()
{
    vec2 pixel = pixel_of_canvas(gl_FragCoord.xy), p = pixel - v_at;
    vec2 ground = tile_of_pixel(pixel) - g.world;
    // the weather of the place seen here: where the thing stands that is seen, else the ground (the rings lie under
    // what stands on it)
    vec2 at = v_kind == WEATHER_RAIN_RINGS ? ground : place(ground);

    out_stand = vec4(0.0);
    if (v_ground_y < near_y(at)) {
        discard;
    }
    if (v_kind == WEATHER_GLINTS) {
        out_col = glint(p);
        out_col.a *= 1.0 - step(0.5, grid(floor(at)).r); // none on a wall
        out_col.rgb = with_gamma(out_col.rgb);
        return;
    }
    vec4 here = grid_between(at, true);
    float there = smoothstep(0.0, 0.25, here.g) * reaches(here), bright = light(here); // (they are seen at night too)

    switch (v_kind) {
    case WEATHER_RAIN:
    case WEATHER_RAIN_RINGS:
        out_col = vec4(vec3(0.8, 0.88, 1.0) * max(bright, 0.6),
                       (v_kind == WEATHER_RAIN ? streak(p, here.g) : ring(p)) * there * max(bright, 0.75));
        break;
    case WEATHER_SNOW:
        out_col = vec4(vec3(0.95, 0.97, 1.0) * max(bright, 0.65), flake(pixel) * there * max(bright, 0.7));
        break;
    default:
        out_col = ember(p); // (embers do not dim at night)
        out_col.a *= there;
        break;
    }
    out_col.rgb = with_gamma(out_col.rgb);
}
