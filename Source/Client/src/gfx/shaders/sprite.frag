// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The pictures: sprites in the world with their light and marks, and everything of the interface.
#extension GL_GOOGLE_include_directive : require
#include "fragment.glsl"
#include "light.glsl"
#include "light_map.glsl"

// what a sprite's effect word does to its colours
vec3 effect(vec3 c, uint fx, vec3 light)
{
    c *= light;
    if ((fx & FX_STONED) != 0u) {
        c = vec3((c.r + c.g + c.b) / 6.0);
    }
    if ((fx & FX_INFRARED) != 0u) {
        c = vec3((c.r + c.g + c.b) / 3.0, 0.0, 0.0);
    }
    if ((fx & FX_UNDERWATER) != 0u) {
        float t = min((c.r + c.g + c.b) / 2.0, 1.0);
        c = vec3((c.r + t) / 3.0, (c.g + t) / 3.0, min(c.b + t, 1.0));
    }
    c = with_gamma(c);
    if ((fx & FX_LIT) != 0u) {
        c = min(c * 2.0, 1.0);
    }
    if ((fx & FX_SELECTED) != 0u) {
        c.g = min(c.g + 0.5, 1.0);
    }
    if ((fx & FX_HIDDEN) != 0u) {
        c = vec3(0.0);
    }
    return c;
}

const vec2 RIGHT = vec2(0.7071, 0.7071), NEAR = vec2(0.7071, -0.7071); // the screen's right and the viewer's side, on the map

float shine = 1.0; // so much brighter than it is painted: what is painted in the shade and has light on it

// The light that shines through a painted arch towards the viewer: of the sources in the room behind it (the ground there
// tells, not only right behind it, which may be in a shadow), and of the sun. What comes from this side does not count: the
// light of a room that falls out of its window does not come back in.
vec3 light_behind(vec2 from)
{
    vec4 sum = vec4(0.0);
    for (int k = 0; k < 4; k++) {
        vec2 p = from + vec2(0.0, 0.4 + float(k));
        if (tile_at(ivec2(floor(p))).g > 0.1) {
            break;
        }
        vec4 to = textureLod(light_from, p / vec2(textureSize(tiles, 0).xy), 0.0);
        sum += vec4(light_of_sources(p) * smoothstep(0.0, 1.0, to.y / max(to.z, 0.01) + 0.3 * float(k)), 1.0);
    }
    vec3 sun = lights.at[0].y <= 0.0 ? vec3(0.0)
                                     : lights.colour[0].rgb * falloff(0, from) * gets_there_once(0, from + vec2(0.0, 0.1), 1.2);
    return max(sum.rgb / max(sum.a, 1.0), sun);
}

// What a pixel of a painted arch (the marble windows) is: 0 the wall, 1 the inside of its hole, 2 the sill below. The arch
// goes over two tiles, of which each picture has a half.
const int ARCH_LEFT = 7, ARCH_TOP[18] = int[](36, 34, 33, 32, 31, 31, 30, 30, 29, 29, 30, 30, 31, 32, 33, 36, 39, 41);
int part_of_arch(vec2 from, bool left)
{
    ivec2 at = ivec2(floor(from + (left ? vec2(16.0, 64.0) : vec2(32.0, 72.0)))); // the column and the row, of both halves
    int column = at.x - ARCH_LEFT;
    if (from.x >= 0.0 || column < 0 || column >= 18 || at.y < ARCH_TOP[column] || at.y > 45 + (column + 1) / 2) {
        return 0;
    }
    return at.y * 2 + column < 91 ? 1 : 2;
}

// The source (of lights) that is a spell on this character: it lights the others, not him. 0 = none
int own_light()
{
    bool sways = ((v_fx >> FX_SWAY_AT) & FX_SWAY_MASK) != 0u; // (that has its place in the wave there)
    int own = sways ? 0 : int((v_fx >> FX_OWN_LIGHT_AT) & FX_OWN_LIGHT);
    return own > 0 ? int(lights.at[0].w + 0.5) + own : 0;
}

// The light on the pixel of a thing that stands on v_stand. A block shows two sides: the left one looks towards -y of
// the map, the right one towards +x, each has the light of the ground before it. What is round has some light from
// every side, but more on the one that is turned to it.
vec3 light_on_thing()
{
    vec2 pixel = pixel_of_canvas(gl_FragCoord.xy);
    vec2 foot = v_stand + g.ground;
    vec2 middle = tile_of_pixel(foot - vec2(0.0, 8.0)) - g.world;
    vec2 from = pixel - foot;
    if ((v_fx & FX_MIRRORED) != 0u) { // who is seen in a mirror has the light he stands in
        return light_on_ground(middle, own_light());
    }
    if ((v_fx & FX_BLOCK) != 0u) {
        float high = float((v_fx >> FX_BLOCK_HEIGHT_AT) & FX_BLOCK_HEIGHT);
        vec2 corner = floor(middle);
        from = floor(from) + 0.5; // a whole pixel of the picture is on one side
        float along = clamp(abs(from.x) / 16.0, 0.07, 0.93);
        // first the top: that of a lowered wall reaches up to where the hole of its window was
        if (from.y < -high - 0.5 - abs(from.x) * 0.5) {
            vec2 top = tile_of_pixel(pixel + vec2(0.0, high)) - g.world;
            return light_on_ground(corner + clamp(top - corner, 0.07, 0.93));
        }
        bool window = (what_is(tile_at(ivec2(corner))) & TILE_HOLE) != 0;
        if (window && from.y < -SILL - 0.5 - abs(from.x) * 0.5 && from.y > -SILL - 17.0) {
            vec2 sill = tile_of_pixel(pixel + vec2(0.0, SILL)) - g.world;
            return 0.72 * light_in_window(ivec2(corner), clamp(sill - corner, 0.0, 1.0));
        }
        if ((what_is(tile_at(ivec2(corner))) & TILE_WINDOW) != 0 && !window) {
            int part = part_of_arch(from, (what_is(tile_at(ivec2(corner) + ivec2(1, 0))) & TILE_WINDOW) != 0);
            if (part != 0) {
                // what shines on the other side of the wall shines on the inside of its hole: at night it is bright, seen
                // from the street, and the sill a little less
                vec3 through = light_behind(corner + vec2(1.0 - along, 1.0));
                vec3 here = light_on_face(on_the_floor(corner + vec2(1.0 - along, -0.12)), 1.3, vec2(0.0, -1.0), 0.1, 1.15, 0);
                float more = smoothstep(-6.0, 6.0, luminance(through) - luminance(here));
                // so that the window stands out from the wall in every light: with light in it the hole (it is painted
                // dark) is brighter than the sill, without any both are darker than the wall
                float lit = more * smoothstep(2.0, 30.0, luminance(through));
                float sill = mix(0.78, 0.6, smoothstep(0.74, 0.84, luminance(lit_by(here)))); // (by a bright wall)
                shine = part == 1 ? mix(0.75, 1.35, lit) : mix(0.7, sill, lit);
                return mix(here, through, more);
            }
        }
        float z = max(-from.y - abs(from.x) * 0.5, 0.0) / TILE_HIGH;
        if (from.x < 0.0) {
            return light_on_face(on_the_floor(corner + vec2(1.0 - along, -0.12)), z, vec2(0.0, -1.0), 0.1, 1.15, 0);
        }
        if ((what_is(tile_at(ivec2(corner) + ivec2(1, 0))) & TILE_HOLE) != 0) { // the side of a window's hole sees least of it
            return 0.45 * light_in_window(ivec2(corner) + ivec2(1, 0), vec2(0.0, along));
        }
        return light_on_face(on_the_floor(corner + vec2(1.12, along)), z, vec2(1.0, 0.0), 0.1, 1.15, 0);
    }
    int door = what_is(tile_at(ivec2(floor(middle)))) & (TILE_DOOR_X | TILE_DOOR_Y);
    if (door != 0) { // a shut one is flat, and seen from one side
        vec2 along = door == TILE_DOOR_X ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
        vec2 facing = door == TILE_DOOR_X ? vec2(0.0, -1.0) : vec2(1.0, 0.0);
        float z = max(-from.y - 8.0 + (door == TILE_DOOR_X ? 0.5 : -0.5) * from.x, 0.0) / TILE_HIGH;
        return light_on_face(floor(middle) + 0.5 + along * clamp(from.x / 16.0, -0.4, 0.4) + facing * 0.4, z, facing, 0.1,
                             1.15, 0);
    }
    float side = clamp(from.x / 12.0, -1.0, 1.0);
    vec2 facing = RIGHT * side + NEAR * sqrt(1.0 - side * side * 0.99);
    return light_on_face(middle + RIGHT * side * 0.2, max(-from.y - 8.0, 0.0) / TILE_HIGH, facing, 0.55, 1.25,
                         own_light());
}

vec3 lit_thing()
{
    vec3 light = lit_by(light_on_thing()); // (sets shine)
    return light * shine;
}

vec3 sprite_light()
{
    return (v_fx & FX_LIGHTED) != 0u ? lit_thing() : vec3(brightness(float(v_fx & 15u)));
}

// The reflection of a character in the puddles (Renderer::reflect): the sprite upside down, its alpha the
// puddle's shape at the pixel's world position (the uniform undoes the zoom and moves to the world), fading with
// the distance from the feet (v_uv.y is 1 there); the wetness of the character's tile is in the vertex alpha.
vec4 reflect_char()
{
    vec4 t = picture(v_uv);
    t.rgb = effect(t.rgb, v_fx, sprite_light());
    float m = puddle_mask(puddle_noise(pixel_of_canvas(gl_FragCoord.xy)), v_col.a);
    float fade = smoothstep(0.0, 1.0, v_uv.y);
    return vec4(mix(t.rgb, vec3(0.1, 0.15, 0.25), 0.35), t.a * m * fade * 0.6);
}

// A sprite with snow settled on it (FX_SNOWY): the pixels
// near the top of the shape turn white to a depth that grows with the snow and wavers along the edge.
vec4 snowy(vec4 t, vec2 uv)
{
    vec2 size = picture_size();
    vec2 px = uv * size;
    vec2 ts = 1.0 / size;
    float amount = float((v_fx >> FX_SNOW_DEPTH_AT) & 255u) / 255.0;
    float h = size.y;
    float n = 0.5 * hash(vec2(floor(px.x / 2.0), 3.0)) + 0.5 * hash(vec2(floor(px.x / 5.0), 9.0));
    // a first dusting that every shape gets as soon as snow settles (a flower is only a few pixels tall), then it deepens
    float depth = (2.2 * smoothstep(0.0, 0.15, amount) + amount * (3.0 + 0.18 * h)) * (0.55 + 0.9 * n);
    // how far this pixel lies below the top of the shape in its column (the picture's top rows are often empty: a
    // flower stands in the lower part of its sprite, so the depth counts from where the shape starts)
    float run = 0.0;
    for (int i = 1; i < 48; i++) {
        float up = float(i);
        if (up > depth + 1.0) {
            break;
        }
        float yy = uv.y - up * ts.y;
        if (yy < 0.0 || picture(vec2(uv.x, yy)).a < 0.1) {
            break;
        }
        run = up;
    }
    float s = (1.0 - smoothstep(depth - 1.5, depth, run)) * step(0.1, t.a);
    float lum = dot(t.rgb, vec3(0.3, 0.59, 0.11));
    vec3 white = vec3(0.93, 0.96, 1.0) * (0.84 + 0.16 * lum);
    // white on white is hard to read: the cap's lower edge is a shade bluer and darker, and its outline against
    // what lies behind it (the ground's snow, a wall) is a thin blue-grey line
    white *= 1.0 - 0.16 * smoothstep(depth - 3.0, depth - 0.5, run);
    vec2 less = max(uv - ts, 0.5 * ts), more = min(uv + ts, 1.0 - 0.5 * ts); // the neighbours, within the picture
    float nb = min(min(picture(vec2(more.x, uv.y)).a, picture(vec2(less.x, uv.y)).a),
                   min(picture(vec2(uv.x, more.y)).a, picture(vec2(uv.x, less.y)).a));
    float rim = (1.0 - step(0.5, nb)) * step(0.1, t.a);
    t.rgb = mix(t.rgb, white, s * 0.94);
    t.rgb = mix(t.rgb, vec3(0.55, 0.62, 0.77), rim * s * 0.8);
    return t;
}

// Plants in the wind (FX_SWAY: the group, 1 tree, 2 bush, 3 plant; FX_WAVE: the tile's place in a travelling wave). The picture is cut into clumps, little irregular patches; each clump
// moves as a piece, by whole pixels, ten times a second, on a one pixel loop that widens in a gust, and the
// outer clumps move farther than the middle ones. The foot of a tree stays where it is. The picture is sampled
// again at where the clump was, so a clump's pixels travel with it.
vec2 clump_seed(vec2 cell, float cs)
{
    return (cell + vec2(0.2 + 0.6 * hash(cell + 3.1), 0.2 + 0.6 * hash(cell + 7.7))) * cs;
}

vec2 clump_move(vec2 px, vec2 size, uint group, float wave_tile)
{
    float cs = group == 1u ? 8.0 : group == 2u ? 6.0 : 5.0;
    float t = floor(g.time * 10.0) / 10.0; // ten poses a second
    // the clump nearest to this pixel
    vec2 c0 = floor(px / cs);
    vec2 best = vec2(0.0);
    float bd = 1e9;
    for (int j = -1; j <= 1; j++) {
        for (int i = -1; i <= 1; i++) {
            vec2 sd = clump_seed(c0 + vec2(float(i), float(j)), cs);
            float d = dot(px - sd, px - sd);
            if (d < bd) {
                bd = d;
                best = sd;
            }
        }
    }
    // the middle of the crown is stiff, the rim loose; a tree's lower part (its trunk) is fixed
    vec2 mid = vec2(size.x * 0.5, size.y * (group == 1u ? 0.4 : 0.6));
    float rim = clamp(length((best - mid) / vec2(size.x * 0.5, size.y * 0.5)), 0.0, 1.0);
    float w = 0.35 + 0.65 * rim;
    if (group == 1u) {
        w *= 1.0 - smoothstep(size.y * 0.55, size.y * 0.75, best.y);
    } else if (group == 3u) {
        w *= 1.0 - smoothstep(size.y * 0.6, size.y, best.y) * 0.8; // a stem is fixed at the ground
    }
    float phase = 6.2831853 * (t / 1.54 - wave_tile / 8.0 - (best.x + 0.25 * best.y) / 69.0);
    float gust = 0.5 + 0.5 * sin(6.2831853 * (t / 9.0 - wave_tile / 16.0));
    gust *= gust;
    float f = g.force;
    float dir = g.lean >= 0.0 ? 1.0 : -1.0;
    float swing = f * (0.9 + 1.3 * gust) * (0.5 - 0.5 * cos(phase));
    vec2 o;
    o.x = dir * w * (abs(g.lean) * 1.5 * f + swing);
    o.y = -w * f * (0.75 + 0.5 * gust) * max(sin(phase), 0.0);
    return floor(o + 0.5);
}

// the picture's position (0..1) to read for this pixel
vec2 sway_uv()
{
    uint group = (v_fx >> FX_SWAY_AT) & FX_SWAY_MASK;
    if (group == 0u || g.force <= 0.02) {
        return v_uv;
    }
    vec2 size = picture_size();
    vec2 px = floor(v_uv * size) + 0.5;
    vec2 px0 = px;
    float wave_tile = float((v_fx >> FX_WAVE_AT) & FX_WAVE_MASK) / 4.0;
    // the whole plant leans a little about its foot (a turn of the picture about the bottom middle, felt most at the
    // top: the foot has no weight); the angle follows the wind and the wave through the tile
    {
        float t = floor(g.time * 10.0) / 10.0;
        float phase = 6.2831853 * (t / 1.54 - wave_tile / 8.0);
        float gust = 0.5 + 0.5 * sin(6.2831853 * (t / 9.0 - wave_tile / 16.0));
        float k = group == 1u ? 0.03 : group == 2u ? 0.06 : 0.12;
        float dir = g.lean >= 0.0 ? 1.0 : -1.0;
        float a = -k * g.force * dir * (abs(g.lean) * 0.7 + 0.5 * sin(phase) * (0.6 + 0.8 * gust * gust));
        vec2 p = px / size;
        vec2 d = p - vec2(0.5, 1.0);
        vec2 turned = vec2(cos(a) * d.x - sin(a) * d.y, cos(a) * d.y + sin(a) * d.x) + vec2(0.5, 1.0);
        px = floor(mix(p, turned, clamp(length(d), 0.0, 1.0)) * size) + 0.5;
    }
    vec2 off = vec2(0.0);
    if (group != 3u) { // flowers and grass only lean
        off = clump_move(px, size, group, wave_tile);
        off = clump_move(px - off, size, group, wave_tile); // the clump this pixel's source belongs to
    }
    vec2 src = px - off;
    if (group == 1u) { // the trunk by the roots does not move: the bottom 20 pixels of the tree (its foot is 5 rows above the picture's
        // bottom edge), and the move grows above it
        float held = 1.0 - smoothstep(size.y - 39.0, size.y - 25.0, px0.y);
        src = px0 + floor((src - px0) * held + 0.5);
    }
    if (src.x < 0.0 || src.y < 0.0 || src.x > size.x || src.y > size.y) {
        return vec2(-1.0);
    }
    return src / size;
}

void main()
{
    out_stand = vec4(0.0); // most of what is drawn is no thing that stands somewhere
    if ((v_fx & FX_FLOOR) != 0u) {
        out_col = picture(v_uv);
        vec3 light = vec3(brightness(float(v_fx & 15u)));
        if ((v_fx & FX_LIGHTED) != 0u) {
            vec2 ground = tile_of_pixel(pixel_of_canvas(gl_FragCoord.xy)) - g.world;
            light = lit_by(light_on_ground(on_the_floor(ground))) * texelFetch(shade, ivec2(gl_FragCoord.xy), 0).rgb;
        }
        out_col.rgb = effect(out_col.rgb, v_fx, light);
        return;
    }
    if ((v_fx & FX_REFLECTION) != 0u) {
        out_col = reflect_char();
        return;
    }
    vec4 t = vec4(1.0);
    vec2 uv = v_uv;
    if (v_layer >= 0) { // (else a plain colour)
        uv = sway_uv();
        t = uv.x < 0.0 ? vec4(0.0) : picture(uv);
    }
    if ((v_fx & FX_SNOWY) != 0u) {
        t = snowy(t, uv);
    }
    if (v_fx != 0u || g.gamma != 5000.0) { // (the brightness, F10, goes for what has no effect too)
        t.rgb = effect(t.rgb, v_fx, sprite_light());
    }
    if ((v_fx & FX_MIRRORED) != 0u) {
        t.a *= step(0.0, v_uv.x) * step(v_uv.x, 1.0) * step(0.0, v_uv.y) * step(v_uv.y, 1.0);
        t.rgb = mix(t.rgb, vec3(0.45, 0.55, 0.7), 0.18);
    }
    out_col = t * v_col;
    out_stand = vec4(v_stand, 0.0, v_stand.x > -29999.0 && out_col.a >= 0.5 ? 1.0 : 0.0);
}
