// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// What falls or rises over the view: rain and the rings where it lands, snowflakes, embers, ice crystals. There are no
// vertices to read: the drawing asks for so many cells (GpuRenderer::weather), and each makes the quad of the one in it,
// or none. All they are comes from hashes of the cell and the time, so they lie on the world: they scale with the zoom
// and stay put as the window scrolls.
#extension GL_GOOGLE_include_directive : require
#define FRAME_AT set = 1, binding = 1
#include "common.glsl"

layout(set = 0, binding = 0) uniform sampler2DArray tex;
layout(set = 1, binding = 0) uniform Canvas { vec2 size; } canvas;
layout(set = 1, binding = 2) uniform Cells {
    ivec2 first; // the cells: from this one
    ivec2 count; // so many each way, and again for the next layer
    uint kind;   // WEATHER_...
} cells;
#include "grid.glsl"

layout(location = 0) flat out uint v_kind;
layout(location = 1) flat out vec2 v_at;       // where it is, in world pixels
layout(location = 2) flat out float v_ground_y; // the ground it belongs to: what stands nearer to the viewer hides it
layout(location = 3) flat out vec4 v_shape;    // by kind, see falling.frag
layout(location = 4) flat out vec4 v_more;
layout(location = 5) flat out vec4 v_look;

// the box round v_at that its picture fills
vec2 box_from;
vec2 box_to;

void box(vec2 from, vec2 to)
{
    box_from = from;
    box_to = to;
}

// the grid at a point of the ground, nothing outside the window
bool tile_at(vec2 ground, out vec4 here)
{
    vec2 t = tile_of_pixel(ground) - g.world;
    if (t.x < 0.0 || t.y < 0.0 || t.x >= grid_size().x || t.y >= grid_size().y) {
        return false;
    }
    here = grid(floor(t));
    return true;
}

// in the first part of its life it comes, in the last it goes
float shown(float life, float come, float go)
{
    return smoothstep(0.0, come, life) * (1.0 - smoothstep(go, 1.0, life));
}

// Rain: a drop falls as a thin slanted streak, lands at a point of the cell, and makes a ring there that grows and
// fades, flat like the ground in the isometric view.
bool rain(vec2 cell, bool streak)
{
    const float period = 1.2, fall_time = 0.22, fall_dist = 70.0, tail = 14.0, life = 0.3;
    vec4 here;
    vec2 c = (cell + 0.1 + 0.8 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * vec2(RAIN_CELL_W, RAIN_CELL_H);
    if (!tile_at(c, here) || here.g <= 0.0) {
        return false;
    }
    float amount = grid_between(tile_of_pixel(c) - g.world, true).g;
    if (hash(cell + 3.0) >= 0.15 + 0.45 * amount) {
        return false;
    }
    float age = fract(g.time / period + hash(cell + 5.0)) * period;
    v_at = c;
    v_ground_y = c.y;
    if (streak) {
        float head = fall_dist * (1.0 - age / fall_time);
        v_shape = vec4(head, tail, 0.0, 0.0);
        float a = g.slant * head, b = g.slant * (head + tail);
        box(vec2(min(a, b) - 1.0, -head - tail), vec2(max(a, b) + 1.0, -head));
        return age < fall_time;
    }
    float grown = (age - fall_time) / life;
    v_shape = vec4(1.5 + 6.0 * grown, 1.0 - grown, 0.0, 0.0);
    box(vec2(-9.0, -5.0), vec2(9.0, 5.0));
    return grown >= 0.0 && grown <= 1.0;
}

// Falling snow: a flake has a landing point in its cell and falls the last stretch to it, slowly, swaying and turning,
// then melts and starts over (the period divides the 100 s the time wraps at, so nothing jumps). It is there only if
// the tile it lands on is under open sky and has snow: none falls through a building. Flakes differ in shape and in
// size, and the far layer is smaller and fainter. Half of them are small pixel-art flakes.
bool snow(vec2 cell, vec2 at, int layer)
{
    const float period = 4.0;
    float fall_time = layer == 0 ? 3.8 : 3.2;
    float fall_dist = layer == 0 ? 60.0 : 84.0;
    float strength = layer == 0 ? 0.6 : 0.95;
    vec2 land = (at + 0.15 + 0.7 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * vec2(SNOW_CELL_W, SNOW_CELL_H);
    float age = fract(g.time / period + hash(cell + 5.0)) * period;
    vec4 here;
    if (age >= fall_time || !tile_at(land, here) || hash(cell + 3.0) >= 0.1 + 0.4 * here.g || here.r > 0.5) {
        return false;
    }
    float life = age / fall_time, fade = shown(life, 0.1, 0.85);
    v_at = land + vec2(sin(life * 9.0 + hash(cell + 7.0) * 6.28) * 5.0 + 0.8 * g.slant * fall_dist * (1.0 - life),
                       -fall_dist * (1.0 - life));
    v_ground_y = land.y;
    if (hash(cell + 53.0) < 0.5) { // a pixel-art flake: the small ones fall far away, all of them near
        v_shape = vec4(-1.0, floor(hash(cell + 59.0) * (layer == 0 ? 10.0 : 16.0)), 0.0, 0.95 * fade);
        box(vec2(-4.0), vec2(4.0));
        return true;
    }
    float pick = hash(cell + 29.0);
    float kind = pick < 0.35 ? 0.0 : pick < 0.6 ? 1.0 : pick < 0.88 ? 2.0 : 3.0;
    float size = (layer == 0 ? 1.3 : 2.2) * (0.6 + 0.9 * hash(cell + 31.0)); // 0.8 .. 3.3 pixels of radius
    size = kind > 2.5 ? size * 1.5 : kind > 0.5 ? size * 1.7 : size;         // crystals need room for their arms
    v_shape = vec4(kind, size, hash(cell + 37.0) * 1.0471976 + life * (hash(cell + 41.0) - 0.5) * 3.0, strength * fade);
    box(vec2(-size - 1.5), vec2(size + 1.5));
    return true;
}

// Rising embers: an ember has a source in its cell, rises from there swaying and leaning with the wind, cools and fades
// out. It is there only if the tile it rises from is under open sky and has ash. Sizes differ, a few are big and glow.
bool ember(vec2 cell, vec2 at, int layer)
{
    const float period = 5.0, rise_time = 4.4;
    float rise = layer == 0 ? 90.0 : 120.0;
    vec2 src = (at + 0.15 + 0.7 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * vec2(EMBER_CELL_W, EMBER_CELL_H);
    float age = fract(g.time / period + hash(cell + 5.0)) * period;
    vec4 here;
    if (age >= rise_time || !tile_at(src, here) || hash(cell + 3.0) >= 0.6 * pow(here.g, 1.2) || here.r > 0.5) {
        return false;
    }
    float life = age / rise_time;
    float phase = hash(cell + 7.0) * 6.28;
    float amp = 1.6 + 2.4 * life;
    float speed = mix(0.6, 1.4, hash(cell + 43.0)); // some rise fast, some lazily
    float tilt = (hash(cell + 47.0) - 0.5) * 0.4;   // up to about 11 degrees off straight up
    float wander = sin(life * 7.0 + phase) * amp + sin(life * 2.3 + phase * 1.7) * amp * 0.8;
    v_at = src + vec2(wander + tilt * rise * life + g.slant * rise * life * 0.8, -rise * speed * life * (1.0 - 0.4 * life));
    v_ground_y = src.y;
    // the way it moves (per unit of life), and so which way the tail trails
    vec2 vel = vec2(7.0 * cos(life * 7.0 + phase) * amp + 1.84 * cos(life * 2.3 + phase * 1.7) * amp * 0.8 + tilt * rise +
                            g.slant * rise * 0.8,
                    -rise * speed * (1.0 - 0.8 * life));
    float big = step(0.93, hash(cell + 23.0));
    float w = mix(0.9, 2.1, hash(cell + 31.0) * hash(cell + 31.0)) * (layer == 0 ? 0.8 : 1.0) * (1.0 + 1.0 * big);
    v_shape = vec4(normalize(vel), w, big);
    v_more = vec4(hash(cell + 71.0) * 6.28, hash(cell + 73.0) * 6.28, w * mix(1.4, 2.8, hash(cell + 37.0)), life);
    v_look = vec4(0.8 + 0.2 * sin(g.time * 19.0 + hash(cell + 13.0) * 6.28), // it flickers,
                  // flares up again now and then on its way: a flash of yellow-white, then back to red,
                  pow(0.5 + 0.5 * sin(life * 13.0 + hash(cell + 61.0) * 6.28), 4.0) * (1.0 - smoothstep(0.5, 0.95, life)),
                  shown(life, 0.08, 0.7), min(14.0 * w, 32.0)); // its glow reaches so far
    box(vec2(-v_look.w), vec2(v_look.w));
    return true;
}

// Diamond dust: ice crystals hang in still air, each one pixel that drifts a pixel or two and glints now and then, the
// flash growing a little cross of light that fades again. The wind does not move it.
bool glint(vec2 cell, vec2 at)
{
    vec2 src = (at + 0.1 + 0.8 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * vec2(GLINT_CELL_W, GLINT_CELL_H);
    vec4 here;
    if (!tile_at(src, here) || hash(cell + 3.0) >= 0.7 * here.g || here.r > 0.5) {
        return false;
    }
    float ph = hash(cell + 7.0) * 6.28;
    float slow = 0.15 + 0.25 * hash(cell + 19.0);
    v_at = floor(src + 2.0 * vec2(sin(g.time * slow + ph), cos(g.time * slow * 0.8 + ph * 1.3)));
    v_ground_y = src.y;
    // a glint: a short bright flash now and then, each crystal at its own pace
    float rate = 0.5 + 0.7 * hash(cell + 23.0);
    float flash = pow(max(sin(g.time * rate + ph * 3.0), 0.0), 14.0), arm = floor(flash * 3.0);
    v_shape = vec4(flash, arm, 0.0, 0.0);
    box(vec2(-arm), vec2(arm + 1.0));
    return true;
}

bool one_of(vec2 cell, vec2 at, int layer)
{
    switch (cells.kind) {
    case WEATHER_RAIN:
        return rain(at, true);
    case WEATHER_RAIN_RINGS:
        return rain(at, false);
    case WEATHER_SNOW:
        return snow(cell, at, layer);
    case WEATHER_EMBERS:
        return ember(cell, at, layer);
    default:
        return glint(cell, at);
    }
}

void main()
{
    const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(0.0, 1.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
                                    vec2(0.0, 1.0));
    int n = gl_VertexIndex / 6, layer = n / (cells.count.x * cells.count.y);
    n %= cells.count.x * cells.count.y;
    vec2 at = vec2(cells.first + ivec2(n % cells.count.x, n / cells.count.x));

    v_kind = cells.kind;
    v_at = vec2(0.0);
    v_shape = v_more = v_look = vec4(0.0);
    v_ground_y = 0.0;
    box(vec2(0.0), vec2(0.0));
    if (!one_of(at + float(layer) * 101.0, at, layer)) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0); // none in this cell
        return;
    }
    vec2 pos = canvas_of_pixel(v_at + mix(box_from, box_to, corners[gl_VertexIndex % 6]));
    gl_Position = vec4(pos.x / canvas.size.x * 2.0 - 1.0, 1.0 - pos.y / canvas.size.y * 2.0, 0.0, 1.0);
}
