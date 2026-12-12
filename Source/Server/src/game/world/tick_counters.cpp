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
 * The client command counts and the tick's counters (tick_counters.h).
 */
#include "core/server.h"
#include "game/world/tick_counters.h"
#include "app/game.h"
#include "app/game_log.h"

void CommandStats::log(void) const
{
    int n, m = 0, tot = 0;

    for (n = 0; n < 256; n++) {
        tot += counts[n];
        if (counts[n] > (unsigned int)m) {
            m = counts[n];
        }
    }

    for (n = 0; n < 256; n++) {
        if (counts[n] > (unsigned int)(m / 16)) {
            xlog("cl type %2d: %5d (%.2f%%)", n, counts[n], 100.0 / tot * counts[n]);
        }
    }
}

int TickCounters::next_to_wake(void)
{
    if (wakeup >= MAXCHARS) {
        wakeup = 1;
    }
    return wakeup++;
}

void TickCounters::advance(void)
{
    int n;

    ctick++;
    if (ctick > 19) {
        ctick = 0;
    }

    cltick++;
    if (cltick > 17) {
        cltick = 0;
        n = merc_cpu_centis();
        if (cl && n > cl) {
            globals()->load = n - cl;
            globals()->load_avg = (int)((globals()->load_avg * 0.0099 + globals()->load * 0.01) * 100);
        }
        cl = n;
    }
}
