#version 450
// The weathers over the view: one quad over the window's whole grid of tiles for each (GpuRenderer::weather). v_uv is
// the position in the grid; the texture holds a pixel per tile: green how much of it there is, red the shelter (1 = it
// does not reach the tile), alpha the light level.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

vec2 size; // of the grid, in tiles
vec2 tile; // where this pixel lies on the ground: the tile of the window, with its fraction

vec4 grid(vec2 t)
{
    return texelFetch(tex, ivec3(clamp(t, vec2(0.0), size - 1.0), 0), 0);
}

// The grid between the tiles' middles. soft: in smooth steps, so that there are no creases along the tiles' borders.
vec4 grid_between(vec2 at, bool soft)
{
    vec2 i = floor(at - 0.5);
    vec2 f = fract(at - 0.5);
    if (soft) {
        f = f * f * (3.0 - 2.0 * f);
    }
    return mix(mix(grid(i), grid(i + vec2(1.0, 0.0)), f.x),
               mix(grid(i + vec2(0.0, 1.0)), grid(i + vec2(1.0, 1.0)), f.x), f.y);
}

// how much of it a tile's shelter lets through: cut in a narrow smooth step at the tile's edge
float reaches(vec4 here)
{
    return 1.0 - smoothstep(0.35, 0.65, here.r);
}

float light(vec4 here)
{
    return brightness(here.a * 15.0);
}

// half a step of noise per pixel, so that soft edges do not band
float grain()
{
    return (hash(gl_FragCoord.xy) - 0.5) / 255.0;
}

// The place whose weather this pixel shows, in tiles of the grid: where the thing seen here stands, which may be well in
// front of the ground it hides (a wall's top covers the ground behind the house), else the ground itself.
bool standing = false; // something stands here
vec2 place(vec2 ground)
{
    vec4 s = texelFetch(stands, ivec2(gl_FragCoord.xy), 0);
    if (s.a < 0.5) {
        return ground;
    }
    standing = true;
    return tile_of_pixel(s.xy + g.ground - vec2(0.0, 8.0)) - g.world; // the middle of its tile
}

// A drop, a flake or an ember belongs to a point on the ground (y in world pixels): what stands nearer to the viewer
// than that hides it. near_y = the middle of the tile of the thing seen here.
float near_y(vec2 at)
{
    return standing ? pixel_of_tile(at + g.world).y : -1e9;
}

// The fog: a slow drifting noise that lies on the world thins and thickens it, so it reads as a bank of mist on the
// ground.
vec4 fog()
{
    vec2 wt = tile + g.world;
    // the place the density is read from is pushed about by a slow noise, so a zone's edge wanders like a bank of mist
    // and is not a straight line along the tiles
    vec2 warp = vec2(value_noise(wt / 3.0 + g.time * vec2(0.03, -0.02)),
                     value_noise(wt / 3.0 + 31.0 - g.time * vec2(0.02, 0.025))) - 0.5;
    vec2 at = place(tile);
    vec2 pushed = at + warp * 2.5;
    // the light blurred over about three tiles: the server's light changes in whole steps from tile to tile and would
    // show as straight-edged terraces
    float level = 0.0;
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            level += (ox == 0 ? 2.0 : 1.0) * (oy == 0 ? 2.0 : 1.0) * grid_between(pushed + vec2(ox, oy), true).a;
        }
    }
    float bright = brightness(level / 16.0 * 15.0);
    float n = 0.65 * value_noise(wt / 4.0 + g.time * vec2(0.035, 0.02)) +
              0.35 * value_noise(wt / 1.6 - g.time * vec2(0.02, 0.05) + 17.0);
    float a = clamp(grid_between(pushed, true).g * (0.5 + 1.0 * n), 0.0, 0.92) * bright; // none over ground in the dark
    a *= reaches(grid_between(at, false)); // (not pushed about: a sheltered tile stays clear up to its own edge)
    return vec4(vec3(0.784, 0.816, 0.831) * bright, a + grain());
}

// The shadows of clouds: a noise laid over the world and carried along by the wind makes their shapes; the cover moves
// the level above which the noise is cloud, so more cover is more and bigger shadows. None at night (no light to shade).
vec4 clouds()
{
    vec2 wt = tile + g.world;
    vec4 here = grid_between(place(tile), true);
    float cover = here.g;
    float n = 0.6 * value_noise(wt / 9.0 + g.cloud / 3.0) + 0.4 * value_noise(wt / 4.5 + g.cloud / 2.0 + 9.0);
    float edge = 0.75 - 0.5 * cover;
    float a = smoothstep(edge, edge + 0.18, n) * 0.42;
    a += (1.0 - a) * 0.3 * cover * cover * cover * cover; // a heavy overcast dims everything
    a *= light(here) * smoothstep(0.0, 0.08, cover) * reaches(here);
    return vec4(0.0, 0.02, 0.06, a + grain());
}

// Puddles, where their noise is above the level of the wetness, with a paler rim where they are shallow
vec4 puddles()
{
    vec4 here = grid_between(tile, true);
    float n = puddle_noise(pixel_of_tile(tile + g.world));
    float level = puddle_level(here.g);
    float rim = 1.0 - smoothstep(level + 0.03, level + 0.11, n);
    vec3 col = mix(vec3(0.07, 0.10, 0.15), vec3(0.28, 0.33, 0.42), rim * 0.6) * max(light(here), 0.35);
    return vec4(col, puddle_mask(n, here.g) * 0.55 * reaches(here));
}

// Snow lying on the ground: it starts as patches where a noise over the ground is high, spreads and joins as the cover
// grows and ends as an even white blanket; a little blue shadow where it is thin, speckled so it does not look flat.
vec4 snow_ground()
{
    vec4 here = grid_between(tile, true);
    vec2 pixel = pixel_of_tile(tile + g.world);
    vec2 t = tile_of_pixel(pixel);
    float n = 0.5 * value_noise(t * 0.9) + 0.3 * value_noise(t * 2.3 + 5.0) + 0.2 * value_noise(t * 6.0 + 11.0);
    float cover = here.g;
    float edge = mix(0.85, 0.0, sqrt(cover)); // noise above this is snow: the first flecks at once, all of it at full cover
    float m = smoothstep(edge, edge + 0.1, n) * smoothstep(0.0, 0.03, cover);
    float speckle = hash(floor(pixel / 2.0)) * 0.08;
    vec3 col = mix(vec3(0.80, 0.86, 0.95), vec3(0.96, 0.98, 1.0), smoothstep(0.2, 1.0, n)) - speckle;
    // none on a tile under a roof, cut at the tile's own edge (blending the shelter between tiles let the snow creep
    // half a tile into a room from the open ground beside its wall)
    return vec4(col * max(light(here), 0.3), m * (0.6 + 0.35 * cover) * (1.0 - step(0.5, grid(floor(tile)).r)));
}

// ---- what falls or rises: laid out on the world's pixels in cells, so it scales with the zoom and stays put as the
// window scrolls. Each cell may hold one, on its own cycle. ----

// Rain: a drop falls as a thin slanted streak, lands at a point of the cell, and makes a ring there that grows and fades, flat like the
// ground in the isometric view. `streaks` draws the falling part (over everything), the other the rings (on the
// ground, before the objects, so a sign stands in front of what splashes behind it).
float drops(vec2 pw, float amount, bool streaks, float hidden_y)
{
    const vec2 size = vec2(26.0, 22.0);
    const float period = 1.2, fall_time = 0.22, fall_dist = 70.0, tail = 14.0, life = 0.3;
    vec2 base = floor(pw / size);
    float best = 0.0;
    for (int k = 0; k < (streaks ? 5 : 2); k++) {
        for (int dx = -1; dx <= 1; dx++) {
            vec2 cell = base + vec2(float(dx), streaks ? float(k) : float(k - 1));
            if (hash(cell + 3.0) >= 0.15 + 0.45 * amount) {
                continue;
            }
            vec2 c = (cell + 0.1 + 0.8 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * size;
            if (c.y < hidden_y) {
                continue;
            }
            float age = fract(g.time / period + hash(cell + 5.0)) * period;
            if (streaks) {
                float head = fall_dist * (1.0 - age / fall_time);
                float dy = c.y - pw.y; // how far above the landing point
                if (age < fall_time && dy >= head && dy <= head + tail && abs(pw.x - (c.x + g.slant * dy)) < 0.9) {
                    best = max(best, (0.35 + 0.3 * amount) * (1.0 - 0.5 * (dy - head) / tail));
                }
            } else {
                float sage = age - fall_time;
                if (sage >= 0.0 && sage <= life) {
                    vec2 d = pw - c;
                    float r = 1.5 + 6.0 * (sage / life);
                    float ring = 1.0 - smoothstep(0.0, 1.0, abs(length(vec2(d.x, d.y * 2.0)) - r));
                    best = max(best, ring * (1.0 - sage / life) * 0.7);
                }
            }
        }
    }
    return best;
}

vec4 rain(bool streaks)
{
    vec2 at = streaks ? place(tile) : tile; // (the rings lie on the ground, under what stands on it)
    vec4 here = grid_between(at, true);
    float bright = light(here);
    float a = drops(pixel_of_tile(tile + g.world), here.g, streaks, near_y(at));
    return vec4(vec3(0.8, 0.88, 1.0) * max(bright, 0.6), // (seen at night)
                a * smoothstep(0.0, 0.25, here.g) * max(bright, 0.75) * reaches(here));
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

// Falling snow: green holds how hard it snows, blue the shelter, alpha the light level. The
// flakes are laid out on the world's pixels in cells; each cell's flake has a landing point in it and falls the last
// stretch to it, slowly, swaying and turning, then melts and starts over (the period divides the 100 s the time
// wraps at, so nothing jumps). A flake is shown only if the tile it lands on is under open sky and has snow: none
// fall through a building. Flakes differ in shape (flake_shape) and in size, and the far layer is smaller and
// fainter. Seen at night (a little dimmer).
float flakes(vec2 pw, vec2 size_tiles, float hidden_y)
{
    const vec2 cell_size = vec2(30.0, 26.0);
    const float period = 4.0;
    float best = 0.0;
    for (int layer = 0; layer < 2; layer++) {
        float fall_time = layer == 0 ? 3.8 : 3.2;
        float fall_dist = layer == 0 ? 60.0 : 84.0;
        float strength = layer == 0 ? 0.6 : 0.95;
        vec2 base = floor(pw / cell_size);
        for (int row = 0; row <= 4; row++) {
            for (int dx = -1; dx <= 1; dx++) {
                vec2 cell = base + vec2(float(dx), float(row)) + float(layer) * 101.0;
                vec2 land = (base + vec2(float(dx), float(row)) + 0.15 + 0.7 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * cell_size;
                float age = fract(g.time / period + hash(cell + 5.0)) * period;
                if (age >= fall_time || land.y < hidden_y) {
                    continue;
                }
                // where it lands: the tile there decides whether it snows there and whether that is open sky
                vec2 lt = tile_of_pixel(land) - g.world;
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec3(floor(lt), 0), 0);
                if (hash(cell + 3.0) >= 0.1 + 0.4 * d.g || d.b > 0.5) {
                    continue;
                }
                float life = age / fall_time;
                vec2 c = land + vec2(sin(life * 9.0 + hash(cell + 7.0) * 6.28) * 5.0 + 0.8 * g.slant * fall_dist * (1.0 - life), -fall_dist * (1.0 - life));
                vec2 p = pw - c;
                if (dot(p, p) > 64.0) {
                    continue;
                }
                if (hash(cell + 53.0) < 0.5) { // a pixel-art flake: the small ones fall far away, all of them near
                    int shape = int(hash(cell + 59.0) * (layer == 0 ? 10.0 : 16.0));
                    float fade = smoothstep(0.0, 0.1, life) * (1.0 - smoothstep(0.85, 1.0, life));
                    best = max(best, pixel_flake(pw, c, shape) * 0.95 * fade);
                    continue;
                }
                float pick = hash(cell + 29.0);
                float kind = pick < 0.35 ? 0.0 : pick < 0.6 ? 1.0 : pick < 0.88 ? 2.0 : 3.0;
                float size = (layer == 0 ? 1.3 : 2.2) * (0.6 + 0.9 * hash(cell + 31.0)); // 0.8 .. 3.3 pixels of radius
                size = kind > 2.5 ? size * 1.5 : kind > 0.5 ? size * 1.7 : size; // crystals need room for their arms
                float turn = hash(cell + 37.0) * 1.0471976 + life * (hash(cell + 41.0) - 0.5) * 3.0;
                float ct = cos(turn), st = sin(turn);
                float fade = smoothstep(0.0, 0.1, life) * (1.0 - smoothstep(0.85, 1.0, life));
                best = max(best, flake_shape(vec2(ct * p.x + st * p.y, -st * p.x + ct * p.y), kind, size) * strength * fade);
            }
        }
    }
    return best;
}

vec4 snowfall()
{
    vec2 at = place(tile);
    vec4 here = grid_between(at, true);
    float bright = light(here);
    float a = flakes(pixel_of_tile(tile + g.world), size, near_y(at));
    return vec4(vec3(0.95, 0.97, 1.0) * max(bright, 0.65), a * smoothstep(0.0, 0.25, here.g) * max(bright, 0.7) * reaches(here));
}

// Rising embers: green holds how thick the ash lies over each tile, blue the shelter, alpha the
// light level. Laid out like the flakes, on the world's pixels in cells: each cell's ember has a source in it, rises
// from there swaying and leaning with the wind, cools and fades out (the period divides the 100 s the time wraps at).
// It is shown only if the tile it rises from is under open sky and has ash. Each is a soft teardrop: a bright
// yellow-white core, a body of orange and a thin red tail that trails behind its way; sizes differ and a few are big
// and glow. Embers do not dim at night.
vec4 ember_at(vec2 pw, vec2 size_tiles, float hidden_y)
{
    const vec2 cell_size = vec2(26.0, 20.0);
    const float period = 5.0;
    const float rise_time = 4.4;
    vec4 best = vec4(0.0);
    for (int layer = 0; layer < 2; layer++) {
        float rise = layer == 0 ? 90.0 : 120.0;
        vec2 base = floor(pw / cell_size);
        for (int row = 0; row <= 7; row++) {
            for (int dx = -1; dx <= 1; dx++) {
                vec2 cell = base + vec2(float(dx), float(row)) + float(layer) * 101.0;
                vec2 src = (base + vec2(float(dx), float(row)) + 0.15 + 0.7 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * cell_size;
                float age = fract(g.time / period + hash(cell + 5.0)) * period;
                if (age >= rise_time || src.y < hidden_y) {
                    continue;
                }
                vec2 lt = tile_of_pixel(src) - g.world;
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec3(floor(lt), 0), 0);
                if (hash(cell + 3.0) >= 0.6 * pow(d.g, 1.2) || d.b > 0.5) {
                    continue;
                }
                float life = age / rise_time;
                float phase = hash(cell + 7.0) * 6.28;
                float amp = 1.6 + 2.4 * life;
                float speed = mix(0.6, 1.4, hash(cell + 43.0));           // some rise fast, some lazily
                float tilt = (hash(cell + 47.0) - 0.5) * 0.4;             // up to about 11 degrees off straight up
                float wander = sin(life * 7.0 + phase) * amp + sin(life * 2.3 + phase * 1.7) * amp * 0.8;
                vec2 c = src + vec2(wander + tilt * rise * life + g.slant * rise * life * 0.8,
                                    -rise * speed * life * (1.0 - 0.4 * life));
                vec2 p = pw - c;
                if (dot(p, p) > 600.0) {
                    continue;
                }
                // the way it moves (per unit of life), and so which way the tail trails
                vec2 vel = vec2(7.0 * cos(life * 7.0 + phase) * amp + 1.84 * cos(life * 2.3 + phase * 1.7) * amp * 0.8 +
                                        tilt * rise + g.slant * rise * 0.8,
                                -rise * speed * (1.0 - 0.8 * life));
                vec2 fwd = normalize(vel);
                float along = -dot(p, fwd);  // > 0 behind the head
                float across = dot(p, vec2(-fwd.y, fwd.x));
                float big = step(0.93, hash(cell + 23.0));
                float w = mix(0.9, 2.1, hash(cell + 31.0) * hash(cell + 31.0)) * (layer == 0 ? 0.8 : 1.0) * (1.0 + 1.0 * big);
                // an odd chunk, not a drop: the radius wanders with the angle (two lumps of its own), a little longer
                // along its way
                float ang = atan(along, across);
                float lump_a = hash(cell + 71.0) * 6.28, lump_b = hash(cell + 73.0) * 6.28;
                float lump = 1.0 + 0.32 * sin(2.0 * ang + lump_a) + 0.22 * sin(3.0 * ang + lump_b);
                float rr = length(vec2(across, along / 1.3)) / (w * lump);
                float head = exp(-rr * rr * 1.6);
                float core = exp(-rr * rr * 7.0);
                // a short smear behind it, as wide as the ember and fading, its edges wavering
                float tl = w * mix(1.4, 2.8, hash(cell + 37.0));
                float tail = step(0.0, along) * exp(-along / tl * 2.2) *
                             exp(-(across * across) / (w * w * (0.9 + 0.4 * sin(along * 1.7 + lump_a)))) * 0.55;
                float glow = exp(-dot(p, p) / (w * w * 14.0)) * (0.16 + 0.16 * big) + exp(-dot(p, p) / (w * w * 70.0)) * (0.04 + 0.04 * big);
                float flicker = 0.8 + 0.2 * sin(g.time * 19.0 + hash(cell + 13.0) * 6.28);
                float i = max(max(head, tail), glow) * flicker;
                // yellow-white at the core, orange through the body, deep red in the tail; it cools as it climbs
                vec3 col = mix(vec3(0.7, 0.1, 0.03), mix(vec3(1.0, 0.45, 0.07), vec3(1.0, 0.93, 0.6), smoothstep(0.45, 1.0, core)),
                               smoothstep(0.08, 0.55, i));
                // it flares up again now and then on its way: a flash of yellow-white, then back to red
                float flare = pow(0.5 + 0.5 * sin(life * 13.0 + hash(cell + 61.0) * 6.28), 4.0) * (1.0 - smoothstep(0.5, 0.95, life));
                col = mix(col, vec3(1.0, 0.85, 0.45), flare * smoothstep(0.1, 0.5, i) * 0.8);
                i = min(1.0, i * (1.0 + 0.6 * flare));
                col = mix(col, vec3(0.55, 0.12, 0.05), smoothstep(0.5, 1.0, life) * 0.6);
                float fade = smoothstep(0.0, 0.08, life) * (1.0 - smoothstep(0.7, 1.0, life));
                float al = clamp(i * 1.5, 0.0, 1.0) * fade;
                if (al > best.a) {
                    best = vec4(col, al);
                }
            }
        }
    }
    return best;
}

vec4 embers()
{
    vec2 at = place(tile);
    vec4 here = grid_between(at, true);
    vec4 e = ember_at(pixel_of_tile(tile + g.world), size, near_y(at));
    return vec4(e.rgb, e.a * smoothstep(0.0, 0.25, here.g) * reaches(here));
}

// Diamond dust: green holds how thick it hangs over each tile, blue the shelter. Ice crystals
// hang in still air: each is one pixel in a cell of the world's pixels that drifts a pixel or two and glints now and
// then, the flash growing a little cross of light that fades again. The wind does not move it.
vec4 dust_at(vec2 pw, vec2 size_tiles, float hidden_y)
{
    const vec2 cell_size = vec2(15.0, 11.0);
    vec2 pp = floor(pw);
    vec4 best = vec4(0.0);
    for (int layer = 0; layer < 2; layer++) {
        vec2 base = floor(pw / cell_size) + float(layer) * 101.0;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                vec2 cell = base + vec2(float(dx), float(dy));
                vec2 src = (cell - float(layer) * 101.0 + 0.1 + 0.8 * vec2(hash(cell + 11.0), hash(cell + 17.0))) * cell_size;
                vec2 lt = tile_of_pixel(src) - g.world;
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec3(floor(lt), 0), 0);
                if (hash(cell + 3.0) >= 0.7 * d.g || d.b > 0.5 || src.y < hidden_y) {
                    continue;
                }
                float ph = hash(cell + 7.0) * 6.28;
                float slow = 0.15 + 0.25 * hash(cell + 19.0);
                vec2 drift = 2.0 * vec2(sin(g.time * slow + ph), cos(g.time * slow * 0.8 + ph * 1.3));
                vec2 sp = floor(src + drift);
                // a glint: a short bright flash now and then, each crystal at its own pace
                float rate = 0.5 + 0.7 * hash(cell + 23.0);
                float flash = pow(max(sin(g.time * rate + ph * 3.0), 0.0), 14.0);
                float arm = floor(flash * 3.0);
                vec2 o = abs(pp - sp);
                float a = 0.0;
                if (o.x < 0.5 && o.y < 0.5) {
                    a = 0.3 + 0.7 * flash;
                } else if (arm >= 1.0 && ((o.y < 0.5 && o.x <= arm) || (o.x < 0.5 && o.y <= arm))) {
                    a = flash * (1.0 - (max(o.x, o.y) - 1.0) / (arm + 1.0)) * 0.8;
                }
                if (a > best.a) {
                    best = vec4(mix(vec3(0.72, 0.86, 1.0), vec3(1.0), flash), a);
                }
            }
        }
    }
    return best;
}

vec4 glints()
{
    vec2 at = place(tile);
    vec4 e = dust_at(pixel_of_tile(tile + g.world), size, near_y(at));
    return vec4(e.rgb, e.a * (1.0 - step(0.5, grid(floor(at)).r))); // none on a wall
}

void main()
{
    size = picture_size();
    tile = v_uv * size;
    out_stand = vec4(0.0);
    switch (v_fx) {
    case WEATHER_FOG:
        out_col = fog();
        break;
    case WEATHER_CLOUDS:
        out_col = clouds();
        break;
    case WEATHER_PUDDLES:
        out_col = puddles();
        break;
    case WEATHER_RAIN:
        out_col = rain(true);
        break;
    case WEATHER_RAIN_RINGS:
        out_col = rain(false);
        break;
    case WEATHER_SNOW:
        out_col = snowfall();
        break;
    case WEATHER_SNOW_GROUND:
        out_col = snow_ground();
        break;
    case WEATHER_EMBERS:
        out_col = embers();
        break;
    default:
        out_col = glints();
        break;
    }
    out_col.rgb = with_gamma(out_col.rgb);
}
