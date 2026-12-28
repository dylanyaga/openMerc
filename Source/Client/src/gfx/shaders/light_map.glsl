// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// The light map as what is lit reads it (GpuRenderer::draw_light): eight pixels a tile.
layout(set = 2, binding = 3) uniform sampler2D light_map; // the light on the ground, or on top of what fills the tile
layout(set = 2, binding = 4) uniform sampler2D light_from; // where it comes from, as the way there from the ground in
                                                          // tiles (red, green; alpha: up) times its strength; blue: the
                                                          // strength of what comes from somewhere
layout(set = 2, binding = 5) uniform sampler2D shade;     // the shadows of things on the ground, a pixel for a pixel

vec3 light_on_ground(vec2 p)
{
    return textureLod(light_map, p / vec2(textureSize(tiles, 0).xy), 0.0).rgb;
}

// ... without what the source `without` (of lights) gives there; 0 = none
vec3 light_on_ground(vec2 p, int without)
{
    vec3 all = light_on_ground(p);
    return without > 0 ? max(all - lights.colour[without].rgb * falloff(without, p) * beside_the_sun(without, p), 0.0) : all;
}

// The place on the ground whose light a floor has. The map has the light of the tops of walls too, and it is read
// smoothly between its pixels: so not over the edge to a wall. Under a wall (its floor is seen through a window) it is
// that of the ground beside it.
vec2 on_the_floor(vec2 p)
{
    ivec2 c = ivec2(floor(p));
    vec2 f = p - vec2(c);
    if (tile_at(c).g > 0.1) {
        const ivec2 sides[4] = ivec2[](ivec2(0, -1), ivec2(1, 0), ivec2(0, 1), ivec2(-1, 0));
        for (int k = 0; k < 8; k++) { // (the room behind it, if there is one)
            vec4 there = tile_at(c + sides[k & 3]);
            if (there.g <= 0.1 && (k > 3 || (what_is(there) & TILE_ROOF) != 0)) {
                return mix(vec2(c) + 0.5 + vec2(sides[k & 3]) * 0.62, p, vec2(1 - abs(sides[k & 3])));
            }
        }
        return p;
    }
    ivec2 to = ivec2(f.x < 0.5 ? -1 : 1, f.y < 0.5 ? -1 : 1);
    bvec2 wall = bvec2(tile_at(c + ivec2(to.x, 0)).g > 0.1, tile_at(c + ivec2(0, to.y)).g > 0.1);
    if (!any(wall) && tile_at(c + to).g > 0.1) {
        wall = bvec2(true);
    }
    return vec2(c) + mix(f, clamp(f, 0.0625, 0.9375), vec2(wall));
}

// The light in the hole of a window in tile c: on its sill and the walls beside it. It goes over from the light on one
// side of the wall to that on the other, the same way in every tile of a wide window.
vec3 light_in_window(ivec2 c, vec2 f)
{
    bool along_x = tile_at(c + ivec2(0, -1)).g <= 0.1 || tile_at(c + ivec2(0, 1)).g <= 0.1; // the way the wall runs
    ivec2 over = along_x ? ivec2(0, 1) : ivec2(1, 0);
    vec2 on = vec2(c) + 0.5 + (f - 0.5) * vec2(over.yx); // the middle of the wall
    vec3 one = light_on_ground(on_the_floor(on - vec2(over) * 0.62));
    vec3 other = light_on_ground(on_the_floor(on + vec2(over) * 0.62));
    return mix(one, other, smoothstep(0.0, 1.0, along_x ? f.y : f.x));
}

// The light of the ground there without what comes from everywhere
vec3 light_of_sources(vec2 p)
{
    vec3 all = light_on_ground(p);
    float part = textureLod(light_from, p / vec2(textureSize(tiles, 0).xy), 0.0).z;
    return all * clamp(part / max(luminance(all), 0.01), 0.0, 1.0);
}

// The light on a surface that looks towards `facing` (on the ground, length 1), z over the ground at p: as much more or
// less than on the ground as it is nearer to the flame or further from it.
// `without`: the source (of lights) whose light it is not to have, 0 = none.
vec3 light_on_face(vec2 p, float z, vec2 facing, float least, float most, int without)
{
    vec2 uv = p / vec2(textureSize(tiles, 0).xy);
    vec3 all = textureLod(light_map, uv, 0.0).rgb;
    vec4 from = textureLod(light_from, uv, 0.0);
    if (without > 0) {
        vec3 to = vec3(lights.at[without].xy - p, lights.at[without].z);
        vec4 own = lights.colour[without] * falloff(without, p) * beside_the_sun(without, p);
        all = max(all - own.rgb, 0.0);
        from = vec4(from.xy - to.xy * own.w, max(from.z - own.w, 0.0), max(from.a - to.z * own.w, 0.0));
    }
    float e = max(luminance(all), 0.01);
    vec3 to = vec3(from.xy, from.a) / max(from.z, 0.01);
    float up = to.z - z, flat_way = dot(to.xy, to.xy) + 1.0;
    float nearer = clamp((flat_way + LIGHT_SPREAD * to.z * to.z) / (flat_way + LIGHT_SPREAD * 2.0 * up * up), 0.4, 1.8);
    // (right under a lamp it comes from above, from no side)
    float turned = dot(facing, to.xy) / max(length(vec3(to.xy, 0.4 * up)), 0.35);
    turned = least < 0.3 ? smoothstep(-0.15, 0.7, turned) : clamp(turned * 0.5 + 0.5, 0.0, 1.0); // (flat, or round)
    return all * (1.0 + clamp(from.z / e, 0.0, 1.0) * (mix(least, most, turned) * nearer - 1.0));
}
