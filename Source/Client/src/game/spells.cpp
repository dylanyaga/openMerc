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
#include "core/common.h"
#include "core/client.h"
#include "game/spells.h"
#include "app/client_root.h"

void SpellTimers::track(void)
{
    int n, v;

    for (n = 0; n < MAXSPELL; n++) {
        v = client().world.pl.active[n];
        if (client().world.pl.spell[n] != est[n].sprite) {
            est[n].sprite = client().world.pl.spell[n];
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = v >= 16; /* seen from its start */
            est[n].step = 0;
        } else if (v < est[n].value) {
            if (est[n].edge) {
                est[n].step = (client().world.ticker - est[n].since) / (est[n].value - v);
            }
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = 1;
        } else if (v > est[n].value) { /* cast again: starts over */
            est[n].value = v;
            est[n].since = client().world.ticker;
            est[n].edge = v >= 16;
            est[n].step = 0;
        }
    }
}

int SpellTimers::ticks_left(int n) const
{
    int left;

    if (!client().world.pl.spell[n] || !est[n].step) {
        return -1;
    }
    /* just after a drop to v, (v + 1) sixteenths are left; at 16 exactly 16 */
    left = (est[n].value >= 16 ? 16 : est[n].value + 1) * est[n].step - (client().world.ticker - est[n].since);
    return max(0, left);
}
