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
#include <stdio.h>
#include "core/common.h"
#include "core/client.h"
#include "game/spells.h"
#include "app/client_root.h"

int spell_ticks_left(int n)
{
    if (!client().world.pl.spell[n] || client().world.pl.spell_perm[n]) {
        return -1;
    }
    return max(0, client().world.pl.spell_end[n] - client().world.ticker);
}

int spell_sixteenths(int n)
{
    int left = spell_ticks_left(n), duration = client().world.pl.spell_duration[n];

    if (left < 0) {
        return 16;
    }
    return min(16, (int)((long long)left * 16 / max(1, duration)));
}

void spell_time_text(int ticks, char *buf, size_t size)
{
    int seconds = (max(0, ticks) + TICKS - 1) / TICKS;

    if (seconds >= 3600) {
        snprintf(buf, size, "%dh%02d", seconds / 3600, seconds / 60 % 60);
    } else {
        snprintf(buf, size, "%d:%02d", seconds / 60, seconds % 60);
    }
}
