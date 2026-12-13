#version 450
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 0) out vec4 out_col;
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 3, binding = 0) uniform Gamma { float gamma; float leff; float time; float world_x; float world_y; } g;

// The software renderer's effect (SpriteCache::do_rgb8_effect) on 0..1 channels.
// fx: light level in the low four bits, flags above: 16 red, 32 green, 64 invisible,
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

// the spell glow (SoftwareRenderer::alphaeffect_magic): a 64 x 64 tent, strength in bits 20.., the tint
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
    vec2 p = tiles + warp * 2.5 - 0.5;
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
    vec2 ps = tiles - 0.5;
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
    if ((v_fx & 262144u) != 0u) {
        vec4 t = texture(tex, v_uv);
        t.rgb = effect(t.rgb, v_fx, lit_level());
        out_col = t;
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
    vec4 t = texture(tex, v_uv);
    if (v_fx != 0u) {
        t.rgb = effect(t.rgb, v_fx, float(v_fx & 15u));
    }
    out_col = t * v_col;
}
