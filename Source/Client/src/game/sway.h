/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Plants that sway in the wind. The map's object sprite numbers that move, by how they move; every other
   sprite stays still. The group and the tile's place in a travelling wave go in the sprite's effect word
   (gfx/fx_bits.h); sprite.frag moves clumps of the picture by whole pixels. */
#pragma once

#include "app/app.h"
#include "gfx/fx_bits.h"

/* the effect bits for a sprite on tile (x, y) of the world: none for what stays still */
inline unsigned sway_bits(int sprite, int world_x, int world_y)
{
    const SpriteSway group = app().sprites.facts(sprite).sways;

    if (group == SpriteSway::None) {
        return 0;
    }
    return ((unsigned)group << FX_SWAY_AT) | (((unsigned)(world_x * 4 + world_y) & FX_WAVE_MASK) << FX_WAVE_AT);
}
