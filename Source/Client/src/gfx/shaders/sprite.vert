#version 450
// a textured, tinted quad corner: pos in canvas pixels, origin top left
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 col;
layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_col;
layout(set = 1, binding = 0) uniform Canvas { vec2 size; } canvas;

void main()
{
    v_uv = uv;
    v_col = col;
    gl_Position = vec4(pos.x / canvas.size.x * 2.0 - 1.0, 1.0 - pos.y / canvas.size.y * 2.0, 0.0, 1.0);
}
