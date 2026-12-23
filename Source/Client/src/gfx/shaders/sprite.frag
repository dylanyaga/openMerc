#version 450
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 3) flat in vec2 v_stand;
layout(location = 0) out vec4 out_col;
// where the thing that is seen at this pixel stands (canvas pixels at zoom 1), alpha 1 = something does; only while the
// world is drawn (GpuRenderer::flip), and what the weather over it reads as `stands`
layout(location = 1) out vec4 out_stand;
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 2, binding = 1) uniform sampler2D stands;
layout(set = 3, binding = 0) uniform Gamma { float gamma; float leff; float time; float world_x; float world_y; float zoom; float zoom_x; float zoom_y; float ground_x; float ground_y; float cloud_x; float cloud_y; float slant; float lean; float force; float pad3; } g;

// What a sprite's effect word does to its colours. fx: light level in the low four bits, flags above: 16 red, 32 green, 64 invisible,
// 128 grey, 256 infravision, 512 underwater.
vec3 effect(vec3 c, uint fx, float light)
{
    if (light > 0.0) {
        c = c * (g.leff / (light * light + g.leff));
    }
    if ((fx & 128u) != 0u) {
        c = vec3((c.r + c.g + c.b) / 6.0);
    }
    if ((fx & 256u) != 0u) {
        c = vec3((c.r + c.g + c.b) / 3.0, 0.0, 0.0);
    }
    if ((fx & 512u) != 0u) {
        float t = min((c.r + c.g + c.b) / 2.0, 1.0);
        c = vec3((c.r + t) / 3.0, (c.g + t) / 3.0, min(c.b + t, 1.0));
    }
    c = min(c * (g.gamma / 5000.0), 1.0);
    if ((fx & 16u) != 0u) {
        c = min(c * 2.0, 1.0);
    }
    if ((fx & 32u) != 0u) {
        c.g = min(c.g + 0.5, 1.0);
    }
    if ((fx & 64u) != 0u) {
        c = vec3(0.0);
    }
    return c;
}

// a glow (FX_TENT): a 64 x 64 tent, strength in bits 20.., the tint
// holds the weights of the three channels (half of them, so 1.5 fits); drawn additively or subtractively
vec4 glow(uint fx)
{
    vec2 p = floor(v_uv * 64.0);
    float e = 32.0;
    if (p.x < 32.0) { e -= 32.0 - p.x; }
    if (p.x > 31.0) { e -= p.x - 31.0; }
    if (p.y < 16.0) { e -= 16.0 - p.y; }
    if (p.y > 55.0) { e -= (p.y - 55.0) * 2.0; }
    e = floor(max(e, 0.0) / float(max(1u, (fx >> 20) & 255u)));
    return vec4(v_col.rgb * 2.0 * e / 32.0, 1.0);
}

// Light of the spell pictures (GpuRenderer::spell_visual): bits 16 and 26 set, drawn additively. Bit 28 = a soft
// blob (Enhance's glow); bit 29 = a sprite silhouette. Bless: bit 27 = the halo (an ellipse ring
// that glints as it turns), else the beam of light (a column that comes down from the top, soft at the sides,
// with a pool of light at its foot). Bits 20..25 (0..63) = how far the beam has come down; the colour and
// the strength come from the vertex.
vec4 bless_light(uint fx)
{
    vec2 e = vec2(v_uv.x * 2.0 - 1.0, v_uv.y * 2.0 - 1.0);
    float k = 0.0;
    if ((fx & 536870912u) != 0u) { // bit 29: the sprite's shape in the vertex colour (the glowing outline)
        return vec4(v_col.rgb, texture(tex, v_uv).a * v_col.a);
    }
    if ((fx & 1073741824u) != 0u) { // bit 30: Blast's ball of fire bursting open; bits 20-25 are the progress
        float p = float((fx >> 20) & 63u) / 63.0;
        float r = length(e);
        float ang = atan(e.y, e.x);
        float wob = 0.5 + 0.5 * sin(ang * 5.0 + p * 6.0) * sin(ang * 3.0 - p * 4.0 + 1.0); // ragged flames
        float big = 0.15 + 0.85 * (1.0 - pow(1.0 - p, 2.5));                                // the ball slows as it grows
        float rr = r / max(big, 0.01) + (wob - 0.5) * 0.3;
        float body = (1.0 - smoothstep(0.5, 1.0, rr)) * pow(1.0 - p, 1.2);
        float heat = clamp(1.0 - rr, 0.0, 1.0);                                              // white-hot inside, red outside
        float ring = exp(-pow((rr - 0.97) / 0.13, 2.0)) * (1.0 - p);
        float flash = exp(-r * r / 0.06) * pow(max(1.0 - p * 5.0, 0.0), 2.0) * 2.0;
        // drawn over the ground (alpha blended), not added to it: fire added to a pale floor only turns it white
        float cover = clamp(body * 1.5 + ring * 0.9 + flash, 0.0, 1.0);
        vec3 col = mix(mix(vec3(0.75, 0.10, 0.02), vec3(1.0, 0.45, 0.06), clamp(heat * 2.0, 0.0, 1.0)),
                       vec3(1.0, 0.92, 0.55), clamp(heat * 2.0 - 1.0, 0.0, 1.0));
        col = mix(col, vec3(1.0, 0.97, 0.85), clamp(flash, 0.0, 1.0));
        if (v_col.r < 0.5) { // asked for in green: the same fire turned sickly
            col = vec3(col.g * 0.7, col.r * 0.72, col.b * 0.6);
        }
        return vec4(col, cover * (1.0 - smoothstep(0.85, 1.0, r)) * v_col.a);
    }
    if ((fx & 268435456u) != 0u) { // bit 28: a soft blob of light with a longer tail below (a glow that is rising)
        float tail = e.y > 0.0 ? 0.9 : 0.3;
        k = exp(-(e.x * e.x / 0.3 + e.y * e.y / tail)) * (1.0 - smoothstep(0.55, 1.0, abs(e.x))) *
            (1.0 - smoothstep(0.55, 1.0, abs(e.y)));
    }
    return vec4(v_col.rgb * k * v_col.a, 1.0);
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
    vec2 pw = s.xy + vec2(g.ground_x, g.ground_y) - vec2(0.0, 8.0); // the middle of its tile, in world pixels
    return vec2(pw.x / 16.0 + pw.y / 8.0, pw.x / 16.0 - pw.y / 8.0) * 0.5 - vec2(g.world_x, g.world_y);
}

// A drop, a flake or an ember belongs to a point on the ground (y in world pixels): what stands nearer to the viewer
// than that hides it. near_y = the middle of the tile of the thing seen here.
float near_y(vec2 at)
{
    return standing ? 8.0 * (at.x + g.world_x - at.y - g.world_y) : -1e9;
}

// The fog over the view (GpuRenderer::fog): v_uv is the position in tiles / the grid's size, the texture holds
// each tile's density in green. The density is read between the tile centres (bilinear by hand: the texture is
// nearest-filtered), a slow drifting noise in tile coordinates thins and thickens it so it reads as a bank of
// mist lying on the ground, and a hair of noise per pixel keeps the soft edges from banding.
// An integer hash of the cell (PCG): the same cell always gives the same value. The sin() hash this replaces lost
// its precision on big arguments (the noise lies on the world, so they are in the hundreds): a lattice point could
// get a different value from each of the cells around it, which showed as straight jumps along the cell borders.
uint pcg(uint v)
{
    uint s = v * 747796405u + 2891336289u;
    uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
    return (w >> 22u) ^ w;
}

float hash(vec2 p)
{
    ivec2 q = ivec2(floor(p));
    uint h = pcg(uint(q.x) + pcg(uint(q.y)));
    return float(h >> 8u) / 16777216.0;
}

// Gradient noise 0..1 on a rotated lattice with quintic blending: value noise on the tile grid showed as
// straight-edged blocks the size of a tile (the isometric view turns the lattice into diamonds); the rotation
// and the gradients leave no lattice to see.
vec2 grad(vec2 i)
{
    float a = hash(i) * 6.2831853;
    return vec2(cos(a), sin(a));
}

float value_noise(vec2 p)
{
    p = mat2(0.8, -0.6, 0.6, 0.8) * p;
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    float a = dot(grad(i), f);
    float b = dot(grad(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0));
    float c = dot(grad(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0));
    float d = dot(grad(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0));
    return clamp(mix(mix(a, b, u.x), mix(c, d, u.x), u.y) * 0.9 + 0.5, 0.0, 1.0);
}

vec4 fog()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 wt = tiles + vec2(g.world_x, g.world_y); // the noise lies on the world, not on the window
    // the place the density is read from is pushed about by a slow noise, so a zone's edge wanders like a
    // bank of mist and is not a straight line along the tiles
    vec2 warp = vec2(value_noise(wt / 3.0 + g.time * vec2(0.03, -0.02)), value_noise(wt / 3.0 + 31.0 - g.time * vec2(0.02, 0.025))) - 0.5;
    vec2 at = place(tiles);
    vec2 p = at + warp * 2.5 - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f); // smooth steps between the tile centres: no creases along the tile borders
    vec2 hi = size - 1.0;
    float d00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0).g;
    float d10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0).g;
    float d01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0).g;
    float d11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0).g;
    float d = mix(mix(d00, d10, f.x), mix(d01, d11, f.x), f.y);
    // the tile's light level (alpha, 0..15 as 0..1), blurred over about three tiles: the server's light changes in
    // whole steps from tile to tile and would show as straight-edged terraces in the fog
    float level = 0.0;
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            vec2 q = i + vec2(float(ox), float(oy));
            float l00 = texelFetch(tex, ivec2(clamp(q, vec2(0.0), hi)), 0).a;
            float l10 = texelFetch(tex, ivec2(clamp(q + vec2(1.0, 0.0), vec2(0.0), hi)), 0).a;
            float l01 = texelFetch(tex, ivec2(clamp(q + vec2(0.0, 1.0), vec2(0.0), hi)), 0).a;
            float l11 = texelFetch(tex, ivec2(clamp(q + vec2(1.0, 1.0), vec2(0.0), hi)), 0).a;
            float w = (ox == 0 ? 2.0 : 1.0) * (oy == 0 ? 2.0 : 1.0);
            level += w * mix(mix(l00, l10, f.x), mix(l01, l11, f.x), f.y);
        }
    }
    level = level / 16.0 * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    float n = 0.65 * value_noise(wt / 4.0 + g.time * vec2(0.035, 0.02)) +
              0.35 * value_noise(wt / 1.6 - g.time * vec2(0.02, 0.05) + 17.0);
    float a = clamp(d * (0.5 + 1.0 * n), 0.0, 0.92) * bright; // none over ground in the dark
    // a tile the fog must not touch (blue: indoors or out of sight; walls are among them) stays clear up to its
    // own edge: the shelter is read without the warp and cut with a narrow smooth step
    vec2 ps = at - 0.5;
    vec2 is = floor(ps);
    vec2 fs = fract(ps);
    float s00 = texelFetch(tex, ivec2(clamp(is, vec2(0.0), hi)), 0).b;
    float s10 = texelFetch(tex, ivec2(clamp(is + vec2(1.0, 0.0), vec2(0.0), hi)), 0).b;
    float s01 = texelFetch(tex, ivec2(clamp(is + vec2(0.0, 1.0), vec2(0.0), hi)), 0).b;
    float s11 = texelFetch(tex, ivec2(clamp(is + vec2(1.0, 1.0), vec2(0.0), hi)), 0).b;
    float shelter = mix(mix(s00, s10, fs.x), mix(s01, s11, fs.x), fs.y);
    a *= 1.0 - smoothstep(0.35, 0.65, shelter);
    a += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    return vec4(vec3(0.784, 0.816, 0.831) * bright, a);
}

// The shadows of clouds (GpuRenderer::clouds): the grid's texture holds the cloud cover in green (the light level
// in alpha, the shelter in blue as for the fog). A noise laid over the world and carried along by the wind makes
// the cloud shapes; the cover moves the level above which the noise is cloud, so more cover is more and bigger
// shadows. Black with soft edges, drawn over the ground; none at night (no light to shade) or under a roof.
vec4 clouds()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 wt = tiles + vec2(g.world_x, g.world_y);
    vec2 p = place(tiles) - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    float cover = t.g;
    float level = t.a * 15.0 / 1.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    vec2 wind = vec2(g.cloud_x, g.cloud_y); // carried by the wind (GpuRenderer's WindDrift)
    float n = 0.6 * value_noise(wt / 9.0 + wind / 3.0) + 0.4 * value_noise(wt / 4.5 + wind / 2.0 + 9.0);
    float edge = 0.75 - 0.5 * cover;
    float a = smoothstep(edge, edge + 0.18, n) * 0.42;
    a += (1.0 - a) * 0.3 * cover * cover * cover * cover; // a heavy overcast dims everything
    a *= bright * smoothstep(0.0, 0.08, cover);
    a *= 1.0 - smoothstep(0.35, 0.65, t.b);
    a += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    return vec4(0.0, 0.02, 0.06, a);
}

// Puddles (GpuRenderer::puddles): green holds how wet the ground is. The puddles are the places where a noise
// laid over the ground (in tiles) is above a level that falls as the ground gets wetter, so they come, grow and
// join as it rains. The same shape is used by the reflections in them (reflect_char).
float puddle_mask(vec2 pw, float wet)
{
    vec2 t = vec2(pw.x / 16.0 + pw.y / 8.0, pw.x / 16.0 - pw.y / 8.0) * 0.5; // tile coordinates
    float n = 0.65 * value_noise(t * 0.55) + 0.35 * value_noise(t * 1.4 + 7.0);
    float level = 0.78 - 0.4 * wet;
    return smoothstep(level, level + 0.025, n) * smoothstep(0.05, 0.2, wet);
}

vec4 puddles()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 p = tiles - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    float level = t.a * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    float m = puddle_mask(pw, t.g);
    // a paler rim where the puddle is shallow
    vec2 tt = vec2(pw.x / 16.0 + pw.y / 8.0, pw.x / 16.0 - pw.y / 8.0) * 0.5;
    float n = 0.65 * value_noise(tt * 0.55) + 0.35 * value_noise(tt * 1.4 + 7.0);
    float lv = 0.78 - 0.4 * t.g;
    float rim = 1.0 - smoothstep(lv + 0.03, lv + 0.11, n);
    vec3 col = mix(vec3(0.07, 0.10, 0.15), vec3(0.28, 0.33, 0.42), rim * 0.6) * max(bright, 0.35);
    float a = m * 0.55;
    a *= 1.0 - smoothstep(0.35, 0.65, t.b);
    return vec4(col, a);
}

// The reflection of a character in the puddles (GpuRenderer::reflect): the sprite upside down, its alpha the
// puddle's shape at the pixel's world position (the uniform undoes the zoom and moves to the world), fading with
// the distance from the feet (v_uv.y is 1 there); the wetness of the character's tile is in the vertex alpha.
vec4 reflect_char()
{
    vec4 t = texture(tex, v_uv);
    t.rgb = effect(t.rgb, v_fx, float(v_fx & 15u));
    vec2 zc = vec2(g.zoom_x, g.zoom_y);
    vec2 pw = zc + (gl_FragCoord.xy - zc) / g.zoom + vec2(g.ground_x, g.ground_y);
    float m = puddle_mask(pw, v_col.a);
    float fade = smoothstep(0.0, 1.0, v_uv.y);
    return vec4(mix(t.rgb, vec3(0.1, 0.15, 0.25), 0.35), t.a * m * fade * 0.6);
}

// Rain (GpuRenderer::rain): green holds how hard it rains, blue the shelter, alpha the light level. The drops are
// laid out on the world (cells of its pixels, the same ones the sprites are drawn in at zoom 1), so the rain scales
// with the zoom and stays put as the window scrolls. Each cell may hold a drop, on its own cycle: it falls as a
// thin slanted streak, lands at a point of the cell, and makes a ring there that grows and fades, flat like the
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

vec4 rain()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    bool streaks = (v_fx & 4194304u) == 0u;
    vec2 at = streaks ? place(tiles) : tiles; // (the rings lie on the ground, under what stands on it)
    vec2 p = at - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    float level = t.a * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    float amount = t.g; // 0..1
    // the rain lies on the world (the same pixels the sprites are drawn in at zoom 1), so it scales with the zoom
    // and stays put as the window scrolls; its drops fall in that space
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    // none where it does not rain: tiles out of sight have no rain at all, and it thins out towards them
    float a = drops(pw, amount, streaks, near_y(at)) * smoothstep(0.0, 0.25, amount) * max(bright, 0.75); // seen at night
    a *= 1.0 - smoothstep(0.35, 0.65, t.b);
    return vec4(vec3(0.8, 0.88, 1.0) * max(bright, 0.6), a);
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

// Falling snow (GpuRenderer::snow): green holds how hard it snows, blue the shelter, alpha the light level. The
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
                vec2 a2 = vec2((land.x / 16.0 + land.y / 8.0) * 0.5, (land.x / 16.0 - land.y / 8.0) * 0.5);
                vec2 lt = a2 - vec2(g.world_x, g.world_y);
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec2(floor(lt)), 0);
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
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 at = place(tiles);
    vec2 p = at - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    float level = t.a * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    float amount = t.g;
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    float a = flakes(pw, size, near_y(at)) * smoothstep(0.0, 0.25, amount) * max(bright, 0.7);
    a *= 1.0 - smoothstep(0.35, 0.65, t.b);
    return vec4(vec3(0.95, 0.97, 1.0) * max(bright, 0.65), a);
}

// Rising embers (GpuRenderer::embers): green holds how thick the ash lies over each tile, blue the shelter, alpha the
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
                vec2 a2 = vec2((src.x / 16.0 + src.y / 8.0) * 0.5, (src.x / 16.0 - src.y / 8.0) * 0.5);
                vec2 lt = a2 - vec2(g.world_x, g.world_y);
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec2(floor(lt)), 0);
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
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 at = place(tiles);
    vec2 p = at - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    vec4 e = ember_at(pw, size, near_y(at));
    e.a *= smoothstep(0.0, 0.25, t.g) * (1.0 - smoothstep(0.35, 0.65, t.b));
    return e;
}

// Diamond dust (GpuRenderer::glints): green holds how thick it hangs over each tile, blue the shelter. Ice crystals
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
                vec2 a2 = vec2((src.x / 16.0 + src.y / 8.0) * 0.5, (src.x / 16.0 - src.y / 8.0) * 0.5);
                vec2 lt = a2 - vec2(g.world_x, g.world_y);
                if (lt.x < 0.0 || lt.y < 0.0 || lt.x >= size_tiles.x || lt.y >= size_tiles.y) {
                    continue;
                }
                vec4 d = texelFetch(tex, ivec2(floor(lt)), 0);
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
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    vec2 at = place(tiles);
    vec4 e = dust_at(pw, size, near_y(at));
    e.a *= 1.0 - step(0.5, texelFetch(tex, ivec2(clamp(floor(at), vec2(0.0), size - 1.0)), 0).b); // none on a wall
    return e;
}

// Snow lying on the ground (GpuRenderer::snow_ground): green holds how deep it lies. It starts as patches where a
// noise over the ground is high (the north sides first, if you like), spreads and joins as the cover grows and ends as
// an even white blanket; a little blue shadow where it is thin, speckled so it does not look flat.
vec4 snow_ground()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 p = tiles - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 hi = size - 1.0;
    vec4 t00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0);
    vec4 t10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0);
    vec4 t01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0);
    vec4 t = mix(mix(t00, t10, f.x), mix(t01, t11, f.x), f.y);
    float level = t.a * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    vec2 a2 = tiles + vec2(g.world_x, g.world_y);
    vec2 pw = vec2(16.0 * (a2.x + a2.y), 8.0 * (a2.x - a2.y));
    vec2 tt = vec2(pw.x / 16.0 + pw.y / 8.0, pw.x / 16.0 - pw.y / 8.0) * 0.5; // tile coordinates
    float n = 0.5 * value_noise(tt * 0.9) + 0.3 * value_noise(tt * 2.3 + 5.0) + 0.2 * value_noise(tt * 6.0 + 11.0);
    float cover = t.g;
    float edge = mix(0.85, 0.0, sqrt(cover)); // noise above this is snow: the first flecks at once, all of it at full cover
    float m = smoothstep(edge, edge + 0.1, n) * smoothstep(0.0, 0.03, cover);
    float speckle = hash(floor(pw / 2.0)) * 0.08;
    vec3 col = mix(vec3(0.80, 0.86, 0.95), vec3(0.96, 0.98, 1.0), smoothstep(0.2, 1.0, n)) - speckle;
    float a = m * (0.6 + 0.35 * cover);
    // none on a tile under a roof, cut at the tile's own edge (blending the shelter between tiles let the snow creep
    // half a tile into a room from the open ground beside its wall)
    a *= 1.0 - step(0.5, texelFetch(tex, ivec2(clamp(floor(tiles), vec2(0.0), hi)), 0).b);
    return vec4(col * max(bright, 0.3), a);
}

// A sprite with snow settled on it (the effect word has bit 10 and the depth 0..255 in bits 20..27): the pixels
// near the top of the shape turn white to a depth that grows with the snow and wavers along the edge.
vec4 snowy(vec4 t, vec2 v_uv)
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 px = v_uv * size;
    vec2 ts = 1.0 / size;
    float amount = float((v_fx >> 20) & 255u) / 255.0;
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
        float yy = v_uv.y - up * ts.y;
        if (yy < 0.0 || texture(tex, vec2(v_uv.x, yy)).a < 0.1) {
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
    float nb = min(min(texture(tex, v_uv + vec2(ts.x, 0.0)).a, texture(tex, v_uv - vec2(ts.x, 0.0)).a),
                   min(texture(tex, v_uv + vec2(0.0, ts.y)).a, texture(tex, v_uv - vec2(0.0, ts.y)).a));
    float rim = (1.0 - step(0.5, nb)) * step(0.1, t.a);
    t.rgb = mix(t.rgb, white, s * 0.94);
    t.rgb = mix(t.rgb, vec3(0.55, 0.62, 0.77), rim * s * 0.8);
    return t;
}


// Plants in the wind (the effect word: bits 12..13 the group, 1 tree, 2 bush, 3 plant; the tile's place in a
// travelling wave in bits 14..15 and 28..31). The picture is cut into clumps, little irregular patches; each clump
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
    uint group = (v_fx >> 12) & 3u;
    if (group == 0u || g.force <= 0.02) {
        return v_uv;
    }
    vec2 size = vec2(textureSize(tex, 0));
    vec2 px = floor(v_uv * size) + 0.5;
    vec2 px0 = px;
    float wave_tile = float(((v_fx >> 28) | (((v_fx >> 14) & 3u) << 4)) & 63u) / 4.0;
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

// A floor tile's light blended across the tile (copysprite_lit): the light level at the diamond's corners is in
// the effect word (left bits 12.., top 20.., bottom 24.., right 28.., four bits each).
// The diamond is the bottom 32 x 16 pixels of the sprite; the blend is bilinear between the corners in the tile
// grid's own directions.
float lit_blend(float left, float top, float bottom, float right)
{
    vec2 px = v_uv * vec2(textureSize(tex, 0));
    float sh = float(textureSize(tex, 0).y);
    float dx = px.x / 32.0;
    float dy = (px.y - (sh - 16.0)) / 16.0;
    float s = clamp(dx + dy - 0.5, 0.0, 1.0);
    float t = clamp(dx - dy + 0.5, 0.0, 1.0);
    return mix(mix(left, top, t), mix(bottom, right, t), s);
}

float lit_level()
{
    return lit_blend(float((v_fx >> 12) & 15u), float((v_fx >> 20) & 15u), float((v_fx >> 24) & 15u), float(v_fx >> 28));
}

void main()
{
    out_stand = vec4(0.0); // most of what is drawn is no thing that stands somewhere
    if ((v_fx & 262144u) != 0u) {
        vec4 t = texture(tex, v_uv);
        t.rgb = effect(t.rgb, v_fx, lit_level());
        out_col = t;
        return;
    }
    if ((v_fx & 8912896u) == 8912896u) { // bits 19 and 23: a reflection
        out_col = reflect_char();
        return;
    }
    if ((v_fx & 1572864u) == 1572864u) { // bits 19 and 20: puddles
        out_col = puddles();
        return;
    }
    if ((v_fx & 524288u) != 0u && (v_fx & 16777216u) != 0u) { // bits 19 and 24: snow falling
        out_col = snowfall();
        return;
    }
    if ((v_fx & 524288u) != 0u && (v_fx & 134217728u) != 0u) { // bits 19 and 27: diamond dust
        out_col = glints();
        return;
    }
    if ((v_fx & 524288u) != 0u && (v_fx & 67108864u) != 0u && (v_fx & 65536u) == 0u) { // bits 19 and 26: rising embers
        out_col = embers();
        return;
    }
    if ((v_fx & 524288u) != 0u && (v_fx & 33554432u) != 0u) { // bits 19 and 25: snow on the ground
        out_col = snow_ground();
        return;
    }
    if ((v_fx & 524288u) != 0u && (v_fx & 6291456u) != 0u) { // rain: bit 21 the streaks, 22 the rings
        out_col = rain();
        return;
    }
    if ((v_fx & 524288u) != 0u) {
        out_col = clouds();
        return;
    }
    if ((v_fx & 67174400u) == 67174400u && (v_fx & 262144u) == 0u) { // bits 16 and 26: Bless's halo and beam
        out_col = bless_light(v_fx);
        return;
    }
    if ((v_fx & 131072u) != 0u) {
        out_col = fog();
        return;
    }
    if ((v_fx & 65536u) != 0u) {
        out_col = glow(v_fx);
        return;
    }
    vec2 uv = sway_uv();
    vec4 t = uv.x < 0.0 ? vec4(0.0) : texture(tex, uv);
    if ((v_fx & 1024u) != 0u) { // snow settled on the sprite
        t = snowy(t, uv);
    }
    if (v_fx != 0u || g.gamma != 5000.0) { // (the brightness, F10, goes for what has no effect too)
        t.rgb = effect(t.rgb, v_fx, float(v_fx & 15u));
    }
    out_col = t * v_col;
    out_stand = vec4(v_stand, 0.0, v_stand.x > -29999.0 && out_col.a >= 0.5 ? 1.0 : 0.0);
}
