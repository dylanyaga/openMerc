/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The light on the floor: see floor_light.h. */
#include "core/compat.h"
#include <cmath>
#include "game/floor_light.h"

/* the 4 x 4 tiles around a corner count, the middle ones most: about three tiles, so the server's whole steps do not
   show */
void FloorLight::update(const ClientMap &map)
{
    static constexpr int weight[4] = {1, 2, 2, 1};

    for (int y = 0; y <= TILEY; y++) {
        for (int x = 0; x <= TILEX; x++) {
            int sum = 0, n = 0;

            for (int dy = max(-2, -y); dy <= 1 && y + dy < TILEY; dy++) {
                for (int dx = max(-2, -x); dx <= 1 && x + dx < TILEX; dx++) {
                    const cmap &t = map[x + dx + (y + dy) * TILEX];

                    if (t.ba_sprite != SPR_EMPTY) {
                        const int w = weight[dx + 2] * weight[dy + 2];

                        sum += (t.light & 15) * w;
                        n += w;
                    }
                }
            }
            level_[x + y * (TILEX + 1)] = n ? (unsigned char)((sum * 2 + n) / (n * 2)) : UNSEEN;
        }
    }
}

float FloorLight::between(float x, float y, int own) const
{
    x = max(0.0f, min((float)TILEX, x));
    y = max(0.0f, min((float)TILEY, y));
    const int cx = min(TILEX - 1, (int)x), cy = min(TILEY - 1, (int)y);
    const float across = x - (float)cx, down = y - (float)cy;

    return std::lerp(std::lerp((float)at(cx, cy, own), (float)at(cx + 1, cy, own), across),
                     std::lerp((float)at(cx, cy + 1, own), (float)at(cx + 1, cy + 1, own), across), down);
}
