/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The preview of added art: a patch of the game's ground seen as the game draws it, a character for scale, and the
   picture standing on the middle tile. */
#ifndef STUDIO_ART_STAGE_H
#define STUDIO_ART_STAGE_H

#include <vector>
#include "gfx/sprite_store.h"
#include "imgui.h"

struct StageScene {
    const Sprite *ground = nullptr; /* a background tile's picture */
    const Sprite *person = nullptr; /* drawn one tile beside the thing */
    const Sprite *thing = nullptr;
    std::vector<const Sprite *> mix; /* new ground tiles: they cover the ground instead, mixed */
    bool row = false;                /* the thing three times in a line, to see how walls join */
};

/* draws the scene into a box of this size at the cursor, `zoom` times the game's size */
void art_stage(const StageScene &scene, ImVec2 size, float zoom);

#endif
