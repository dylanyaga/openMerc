// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// Gradient noise 0..1, read from the texture noise_picture() makes (gfx/noise.h), on a turned lattice: on the tiles' own
// one it showed as straight-edged blocks the size of a tile. It repeats after NOISE_UNITS, more than the view is wide.
layout(set = 2, binding = 2) uniform sampler2D noise;

float smooth_noise(vec2 p)
{
    return textureLod(noise, mat2(0.8, -0.6, 0.6, 0.8) * p / float(NOISE_UNITS), 0.0).r;
}

// ---- puddles: their shape is asked for by the puddles and by what is reflected in them ----

// how high the noise of the puddles is here (a world pixel), and the level above which it is a puddle: it falls as the
// ground gets wetter, so they come, grow and join as it rains
float puddle_noise(vec2 pixel)
{
    vec2 t = tile_of_pixel(pixel);
    return 0.65 * smooth_noise(t * 0.55) + 0.35 * smooth_noise(t * 1.4 + 7.0);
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
