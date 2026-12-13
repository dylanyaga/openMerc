#version 450
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 0) out vec4 out_col;
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 3, binding = 0) uniform Gamma { float gamma; float leff; float time; } g;

// The software renderer's effect (SpriteCache::do_rgb8_effect) on 0..1 channels.
// fx: light level in the low four bits, flags above: 16 red, 32 green, 64 invisible,
// 128 grey, 256 infravision, 512 underwater.
vec3 effect(vec3 c, uint fx)
{
    float light = float(fx & 15u);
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
float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float value_noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

vec4 fog()
{
    vec2 size = vec2(textureSize(tex, 0));
    vec2 tiles = v_uv * size;
    vec2 p = tiles - 0.5;
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 hi = size - 1.0;
    float d00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0).g;
    float d10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0).g;
    float d01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0).g;
    float d11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0).g;
    float d = mix(mix(d00, d10, f.x), mix(d01, d11, f.x), f.y);
    // the tile's light level (alpha, 0..15 as 0..1) between the centres, as dark as the ground it lies on
    float l00 = texelFetch(tex, ivec2(clamp(i, vec2(0.0), hi)), 0).a;
    float l10 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 0.0), vec2(0.0), hi)), 0).a;
    float l01 = texelFetch(tex, ivec2(clamp(i + vec2(0.0, 1.0), vec2(0.0), hi)), 0).a;
    float l11 = texelFetch(tex, ivec2(clamp(i + vec2(1.0, 1.0), vec2(0.0), hi)), 0).a;
    float level = mix(mix(l00, l10, f.x), mix(l01, l11, f.x), f.y) * 15.0;
    float bright = level > 0.0 ? g.leff / (level * level + g.leff) : 1.0;
    float n = 0.65 * value_noise(tiles / 4.0 + g.time * vec2(0.035, 0.02)) +
              0.35 * value_noise(tiles / 1.6 - g.time * vec2(0.02, 0.05) + 17.0);
    float a = clamp(d * (0.5 + 1.0 * n), 0.0, 0.92) * bright; // none over ground in the dark
    a += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    return vec4(vec3(0.784, 0.816, 0.831) * bright, a);
}

void main()
{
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
        t.rgb = effect(t.rgb, v_fx);
    }
    out_col = t * v_col;
}
