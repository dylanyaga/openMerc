// What the shaders share: the frame's numbers, the effect words, the light, the tiles' grid and the noise.
#extension GL_GOOGLE_include_directive : require
#include "../fx_bits.h"

layout(location = 0) in vec2 v_uv;
layout(location = 1) in vec4 v_col;
layout(location = 2) flat in uint v_fx;
layout(location = 3) flat in vec2 v_stand;
layout(location = 4) flat in int v_layer;
layout(location = 0) out vec4 out_col;
// where the thing that is seen at this pixel stands (canvas pixels at zoom 1), alpha 1 = something does; only while the
// world is drawn (GpuRenderer::draw_canvas), and what the weather over it reads as `stands`
layout(location = 1) out vec4 out_stand;
layout(set = 2, binding = 0) uniform sampler2DArray tex; // pictures of one size; v_layer is the quad's
layout(set = 2, binding = 1) uniform sampler2D stands;
// GpuRenderer::ShaderFrame
layout(set = 3, binding = 0) uniform Frame {
    vec2 world;     // the map position of the window's first tile
    vec2 ground;    // canvas pixel (at zoom 1) + ground = world pixel
    vec2 cloud;     // how far the wind has carried the clouds
    vec2 zoom_at;   // the world is zoomed about this canvas point
    float zoom;
    float time;     // seconds
    float gamma;    // the brightness, 5000 = as it is
    float falloff;  // how fast it gets dark with the light levels
    float slant;    // the wind: how a falling drop leans,
    float lean;     // which way it pushes on the screen, -1..1,
    float force;    // and how strong it is, 0..1
    float unused;
} g;

// ---- the quad's picture ----

vec2 picture_size()
{
    return vec2(textureSize(tex, 0).xy);
}

vec4 picture(vec2 uv) // (it repeats past its edges)
{
    return texture(tex, vec3(uv, float(v_layer)));
}

// how bright a light level is: 0 = full light, 15 = the dark
float brightness(float level)
{
    return level > 0.0 ? g.falloff / (level * level + g.falloff) : 1.0;
}

// F10's brightness, which goes for the whole canvas
vec3 with_gamma(vec3 colour)
{
    return min(colour * (g.gamma / 5000.0), 1.0);
}

// ---- the world's pixels (the sprites' at zoom 1) and its tiles ----

vec2 pixel_of_tile(vec2 tile)
{
    return vec2(16.0 * (tile.x + tile.y), 8.0 * (tile.x - tile.y));
}

vec2 tile_of_pixel(vec2 pixel)
{
    return vec2(pixel.x / 16.0 + pixel.y / 8.0, pixel.x / 16.0 - pixel.y / 8.0) * 0.5;
}

// ---- noise ----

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

// ---- puddles: their shape is asked for by the puddles and by what is reflected in them ----

// how high the noise of the puddles is here (a world pixel), and the level above which it is a puddle: it falls as the
// ground gets wetter, so they come, grow and join as it rains
float puddle_noise(vec2 pixel)
{
    vec2 t = tile_of_pixel(pixel);
    return 0.65 * value_noise(t * 0.55) + 0.35 * value_noise(t * 1.4 + 7.0);
}

float puddle_level(float wet)
{
    return 0.78 - 0.4 * wet;
}

float puddle_mask(float noise, float wet)
{
    float level = puddle_level(wet);
    return smoothstep(level, level + 0.025, noise) * smoothstep(0.05, 0.2, wet);
}
