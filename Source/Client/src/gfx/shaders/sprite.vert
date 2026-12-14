#version 450
// a textured, tinted quad corner: pos in canvas pixels, origin top left
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 col;
layout(location = 3) in uint fx;
layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_col;
layout(location = 2) flat out uint v_fx;
layout(set = 1, binding = 0) uniform Canvas { vec2 size; vec2 pad; vec4 wind; } canvas; // wind: time, lean, strength 0..1

void main()
{
    v_uv = uv;
    v_col = col;
    v_fx = fx;
    vec2 p = pos;
    uint group = (fx >> 12) & 3u;
    if (group != 0u && (fx & 262144u) == 0u) {
        // a plant in the wind: its top moves, its foot stays (the quad's top edge has uv.y 0). The group is how far
        // and how fast (tree, bush, plant), bits 28..31 give each tile its own phase so they don't move together.
        float amp = group == 1u ? 3.0 : group == 2u ? 1.8 : 2.5;
        float rate = group == 1u ? 1.1 : group == 2u ? 1.9 : 2.8;
        float phase = float(fx >> 28) * 0.41;
        float t = canvas.wind.x;
        float s = canvas.wind.z;
        float swing = sin(t * rate + phase) * 0.6 + sin(t * rate * 0.37 + phase * 2.3) * 0.4;
        float top = 1.0 - uv.y;
        p.x += amp * (0.25 + 1.75 * s) * (canvas.wind.y * 0.7 + swing * 0.5) * top * top;
    }
    gl_Position = vec4(p.x / canvas.size.x * 2.0 - 1.0, 1.0 - p.y / canvas.size.y * 2.0, 0.0, 1.0);
}
