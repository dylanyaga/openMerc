/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/*
 * The noise the fog, the clouds, the puddles and the snow on the ground are
 * made of (shaders/noise.glsl): worked out once at the start instead of at
 * every pixel of every frame.
 */
#ifndef OPENMERC_NOISE_H
#define OPENMERC_NOISE_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gfx/fx_bits.h"

/* gradient noise as NOISE_UNITS * NOISE_STEPS squared grey pixels (0..255, 128 in the middle), its right edge going on at
   the left and its lower one at the top */
inline std::vector<unsigned char> noise_picture(void)
{
    constexpr int U = NOISE_UNITS, S = NOISE_STEPS, N = U * S;
    std::vector<float> gradient((size_t)U * U * 2); /* a direction at every point of the lattice */
    std::vector<unsigned char> picture((size_t)N * N);
    auto pcg = [](uint32_t v) {
        const uint32_t s = v * 747796405u + 2891336289u, w = ((s >> ((s >> 28) + 4)) ^ s) * 277803737u;

        return (w >> 22) ^ w;
    };

    for (int n = 0; n < U * U; n++) {
        const float angle = (float)(pcg((uint32_t)(n % U) + pcg((uint32_t)(n / U))) >> 8) / 16777216.0f * 6.2831853f;

        gradient[(size_t)n * 2] = std::cos(angle);
        gradient[(size_t)n * 2 + 1] = std::sin(angle);
    }
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            const float fx = ((float)(x % S) + 0.5f) / S, fy = ((float)(y % S) + 0.5f) / S;
            const float u = fx * fx * fx * (fx * (fx * 6 - 15) + 10), v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
            auto corner = [&](int dx, int dy) {
                const size_t at = (size_t)((y / S + dy) % U * U + (x / S + dx) % U) * 2;

                return gradient[at] * (fx - (float)dx) + gradient[at + 1] * (fy - (float)dy);
            };
            const float top = std::lerp(corner(0, 0), corner(1, 0), u), low = std::lerp(corner(0, 1), corner(1, 1), u);

            picture[(size_t)y * N + (size_t)x] =
                    (unsigned char)std::lround(std::clamp(std::lerp(top, low, v) * 0.9f + 0.5f, 0.0f, 1.0f) * 255.0f);
        }
    }
    return picture;
}

#endif
