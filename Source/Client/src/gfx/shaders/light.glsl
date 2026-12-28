// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// The light of the world, shared by what makes the light map (light.frag), what throws shadows (shadow.frag) and what is
// lit (sprite.frag, weather.frag). Positions are tiles of the window with their fractions, heights are tiles too.

// the tiles (GpuRenderer::light): red the light that comes from everywhere, green how high what fills the tile is,
// blue how much of the sun the clouds leave, alpha what it is (TILE_ROOF, TILE_WINDOW ...)
layout(set = 2, binding = 6) uniform sampler2DArray tiles;

// the sources; the first one is the sun (the moon): where it is as a direction, and how steep it stands
layout(set = 3, binding = 1) uniform Lights {
    vec4 at[LIGHTS_MOST];     // x, y, height; w: what is left of it where the sun shines
    vec4 colour[LIGHTS_MOST]; // its strength in each colour; w: all of it
} lights;

const float ROOF = 2.3;       // how high walls and roofs are
const float SILL = 16.0;      // the hole of a window is so many pixels over the ground,
const vec2 HOLE = vec2(0.82, 1.84); // and from here to here in tiles
const float ROOM_SHINES = 9.0; // a window gives so much more than the lamp behind it: the whole lit room shines out

vec4 tile_at(ivec2 at)
{
    return texelFetch(tiles, ivec3(clamp(at, ivec2(0), textureSize(tiles, 0).xy - 1), 0), 0);
}

int what_is(vec4 tile)
{
    return int(tile.a * 255.0 + 0.5);
}

// from tile to tile in smooth steps, but a wall's top has its own and gives none to the floor beside it
float ambient_at(vec2 p)
{
    const int ROOM = TILE_ROOF | TILE_HIDDEN;
    vec4 here = tile_at(ivec2(floor(p)));
    int room = what_is(here) & ROOM;
    if (here.g > 0.1 && (room & TILE_HIDDEN) == 0) {
        return LIGHT_UNIT * here.r;
    }
    vec2 i = floor(p - 0.5), f = p - 0.5 - i;
    vec2 sum = vec2(0.0);
    for (int k = 0; k < 4; k++) {
        ivec2 o = ivec2(k & 1, k >> 1);
        vec4 t = tile_at(ivec2(i) + o);
        // (a room's light ends at its door, and where nobody sees into it)
        if ((t.g <= 0.1 || (room & TILE_HIDDEN) != 0) && (what_is(t) & ROOM) == room) {
            sum += vec2(t.r, 1.0) * (o.x == 0 ? 1.0 - f.x : f.x) * (o.y == 0 ? 1.0 - f.y : f.y);
        }
    }
    return LIGHT_UNIT * (sum.y > 0.0 ? sum.x / sum.y : here.r);
}

// Whether a ray that crosses the wall of tile c goes through the painted arch in it (the marble windows): one opening over
// two tiles of a wall along x, round at the top (its picture: part_of_arch in sprite.frag). `high`: it has to be between the sill and the arch too.
bool through_arch(ivec2 c, vec2 p, vec2 d, float z0, float z1, bool high)
{
    float s = (float(c.y) + 0.5 - p.y) / (abs(d.y) < 1e-5 ? 1e-5 : d.y); // in the middle of the wall
    float x = p.x + d.x * s - float(c.x);
    if (s < 0.0 || s > 1.0 || x < 0.0 || x >= 1.0) {
        return true; // (it gets there in the tile beside this one, which is asked then)
    }
    bool left = (what_is(tile_at(c + ivec2(1, 0))) & TILE_WINDOW) != 0;
    float u = (x + (left ? 0.0 : 1.0) - 1.0) / 0.56, z = mix(z0, z1, s);
    return abs(u) < 1.0 && (!high || (z > 0.7 && z < 1.25 + 0.53 * sqrt(1.0 - u * u)));
}

// how strong the sun (the moon) is, 0..1
float day()
{
    return min(lights.colour[0].w / (LIGHT_UNIT * (1.0 - SKY_PART)), 1.0);
}

// Whether a ray gets from p, z0 over the ground, to `to`, z1 over it. It goes from tile to tile; what fills one of them
// stops it when it is higher than the ray there (a window only above and below its hole), and so does a roof the ray
// would have to go up through. The sun shines through a window or an open door into a room that way. A lamp's light
// comes out of a window from the whole room, from its walls and its ceiling too: more of it, and onto all of the ground
// but the strip right below the sill. By day what comes out of a room, by a window or a door, hardly shows.
float gets_through(vec2 p, float z0, vec2 to, float z1, bool lamp)
{
    bool out_of = lamp && (what_is(tile_at(ivec2(floor(p)))) & TILE_ROOF) == 0 &&
                  (what_is(tile_at(ivec2(floor(to)))) & TILE_ROOF) != 0;
    bool in_hole = false;
    float part = out_of ? 1.0 - (1.0 - LAMP_BY_DAY) * day() : 1.0;
    vec2 d = to - p;
    vec2 way = 1.0 / max(abs(d), vec2(1e-5));
    ivec2 go = ivec2(d.x < 0.0 ? -1 : 1, d.y < 0.0 ? -1 : 1);
    ivec2 c = ivec2(floor(p)), size = textureSize(tiles, 0).xy;
    vec2 next = vec2(d.x < 0.0 ? fract(p.x) : 1.0 - fract(p.x), d.y < 0.0 ? fract(p.y) : 1.0 - fract(p.y)) * way;
    bool under = z0 < ROOF - 0.4 && z1 >= ROOF;
    int is = what_is(tile_at(c));
    for (int i = 0; i < 28; i++) {
        float t = min(next.x, next.y);
        if ((is & (TILE_DOOR_X | TILE_DOOR_Y)) != 0) { // does it go through the door in the middle of this tile?
            vec2 at = (vec2(c) + 0.5 - p) / mix(d, vec2(1e-5), equal(d, vec2(0.0)));
            float s = (is & TILE_DOOR_X) != 0 ? at.y : at.x;
            vec2 there = abs(p + d * s - vec2(c) - 0.5);
            if (s > 0.0 && s < 1.0 && max(there.x, there.y) <= 0.5001 && mix(z0, z1, s) < ROOF) {
                return 0.0;
            }
        }
        if (under && (is & TILE_ROOF) != 0) { // does it go up through the roof of this tile?
            float up = (ROOF - z0) / (z1 - z0);
            if (up <= t) {
                return 0.0;
            }
        }
        if (t >= 1.0) {
            return part;
        }
        float out_from_wall = t * (next.x < next.y ? abs(d.x) : abs(d.y));
        if (next.x < next.y) {
            c.x += go.x;
            next.x += way.x;
        } else {
            c.y += go.y;
            next.y += way.y;
        }
        if (c.x < 0 || c.y < 0 || c.x >= size.x || c.y >= size.y) {
            return part;
        }
        vec4 there = texelFetch(tiles, ivec3(c, 0), 0);
        is = what_is(there);
        float z = mix(z0, z1, t);
        if (under && (is & TILE_ROOF) != 0 && z >= ROOF) {
            under = false; // it is over the roofs already
        }
        if (there.g * HEIGHT_UNIT > z + 0.02 && min(next.x, next.y) < 1.0) { // (not the tile the source is in)
            if ((is & TILE_WINDOW) == 0) {
                return 0.0;
            }
            if ((is & TILE_HOLE) == 0 ? !through_arch(c, p, d, z0, z1, !out_of) : (z < HOLE.x && !out_of) || z > HOLE.y) {
                return 0.0;
            }
            if (out_of && !in_hole) { // (the first tile of the hole)
                in_hole = true;
                part *= ROOM_SHINES * smoothstep(0.25, 1.1, out_from_wall);
            }
        }
    }
    return part;
}

// one ray to the middle of light n
float gets_there_once(int n, vec2 p, float z)
{
    vec4 at = lights.at[n];
    if (n == 0) {
        return z >= ROOF - 0.1 ? 1.0 : gets_through(p, z, p + at.xy * (ROOF + 0.05 - z) / at.z, ROOF + 0.05, false);
    }
    return at.z <= z ? 0.0 : gets_through(p, z, at.xy, at.z, true);
}

// how much of light n gets to p, z over the ground, 0..1: a few rays to a source that has a size, so the edge of a
// shadow gets softer the farther it is from what throws it
float gets_there(int n, vec2 p, float z)
{
    vec4 at = lights.at[n];
    float all = 0.0;
    if (n == 0) {
        if (z >= ROOF - 0.1) {
            return 1.0;
        }
        float far = (ROOF + 0.05 - z) / at.z;
        for (int k = 0; k < 4; k++) {
            float turn = (float(k) - 1.5) * 0.035;
            vec2 dir = vec2(at.x - at.y * turn, at.y + at.x * turn);
            all += gets_through(p, z, p + dir * far * (1.0 + (float(k & 1) - 0.5) * 0.12), ROOF + 0.05, false);
        }
        return all / 4.0;
    }
    if (at.z <= z) {
        return 0.0; // it shines from below the top of this wall
    }
    vec2 d = at.xy - p;
    vec2 aside = vec2(-d.y, d.x) / max(length(d), 0.01) * 0.09;
    for (int k = -1; k <= 1; k++) {
        all += gets_through(p, z, at.xy + aside * float(k), at.z, true);
    }
    return all / 3.0;
}

// the light n gives on the ground there if nothing is in the way, as a part of its strength (LightScene::reaches())
float falloff(int n, vec2 p)
{
    if (n == 0) {
        return tile_at(ivec2(floor(p))).b;
    }
    vec2 d = lights.at[n].xy - p;
    float far = length(d), spread = LIGHT_SPREAD * lights.at[n].z * lights.at[n].z;
    return (1.0 - smoothstep(0.75, 1.0, far / LIGHT_REACH(lights.colour[n].w))) *
           (1.0 + 0.25 * spread) / (dot(d, d) + 1.0 + spread);
}

// What is left of light n there by day, when `sun` of the sun gets there: beside the sun it hardly shows, in the shade of
// a wall there is all of it. (It is not asked for the shadows of things: they would be lit, and not be seen.)
float beside_the_sun(int n, vec2 p, float sun)
{
    bool roof = (what_is(tile_at(ivec2(floor(p)))) & TILE_ROOF) != 0;
    return roof ? 1.0 : 1.0 - (1.0 - lights.at[n].w) * day() * falloff(0, p) * sun;
}

// the same with one ray to the sun
float beside_the_sun(int n, vec2 p)
{
    return n == 0 || day() <= 0.0 ? 1.0 : beside_the_sun(n, p, gets_there_once(0, p, 0.0));
}

float luminance(vec3 c)
{
    return dot(c, vec3(0.3, 0.59, 0.11));
}

// what light makes of a colour: as bright as the server's light level for so much light (its steps in light_level(),
// view_sync.cpp, as a line), and its colour
vec3 lit_by(vec3 light)
{
    float e = max(luminance(light), 0.0);
    float level = 15.0 - 0.5 * min(e, 16.0) - 0.25 * clamp(e - 16.0, 0.0, 16.0) - 0.09375 * clamp(e - 32.0, 0.0, 32.0);
    return brightness(level) * mix(vec3(1.0), light / max(e, 0.01), 0.55 * smoothstep(0.0, 4.0, e));
}
