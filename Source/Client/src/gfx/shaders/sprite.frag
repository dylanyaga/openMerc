#version 450
layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 0) out vec4 out_col;
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 3, binding = 0) uniform Gamma { float gamma; float leff; } g;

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

void main()
{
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
