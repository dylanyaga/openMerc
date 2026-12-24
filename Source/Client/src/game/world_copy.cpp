/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include <stdlib.h>
#include "core/common.h"
#include "game/world_copy.h"

void WorldCopy::tick(void)
{
    ticker++;
    lights.time = (lights.time + 1) % SKY_DAY;
    if (!map) {
        return;
    }
    map.tick();
    for (WeatherLayer *layer : {&fog, &clouds, &rain, &ash, &dust, &snow, &snowcover, &puddles}) {
        layer->update(map, zones);
    }
    snow_depth.update(map, snowcover);
}

void WorldCopy::start(void)
{
    map = (struct cmap *)calloc(TILEX * TILEY, sizeof(struct cmap));
    for (int n = 0; n < TILEX * TILEY; n++) {
        map[n].ba_sprite = SPR_EMPTY;
    }
}
