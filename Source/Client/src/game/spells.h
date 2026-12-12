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
 * The active spells' time left (modern layout's spell panel).
 *
 * The server sends a spell's time left only as sixteenths of its duration
 * (pl.active, 16 = just cast). The client times the sixteenths: once it has
 * seen one pass from start to end (the spell appearing at 16, or one drop to
 * the next), it knows a sixteenth's length and estimates the rest.
 * SpellTimers is that estimate (client().spells); spells_view.cpp draws it.
 */
#ifndef OPENMERC_SPELLS_H
#define OPENMERC_SPELLS_H

#include "core/common.h"
#include "game/panel.h"

class SpellTimers {
  public:
    void track(void);            /* look at the character's spells now (once a frame) */
    int ticks_left(int n) const; /* the estimated time left of spell slot n in ticks, -1 = not known yet */

  private:
    struct Slot {
        int sprite = 0; /* the spell this slot shows (a new one starts over) */
        int value = 0;  /* pl.active last seen */
        int since = 0;  /* ticker when it became that value */
        int edge = 0;   /* since is the start of a sixteenth (cast, or a drop) */
        int step = 0;   /* ticks per sixteenth, 0 = not known yet */
    } est[20];
};

extern const Panel spells_panel; /* the active spells (modern) */

#endif
