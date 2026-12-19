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
 * The server sends each spell's exact length and time left when it is cast
 * (and again when something other than time changes it); the client counts
 * down by its own ticker (pl.spell_end is the tick it runs out at).
 * spells_view.cpp draws the icon, faded as the time runs out, with the time
 * beneath it.
 */
#ifndef OPENMERC_SPELLS_H
#define OPENMERC_SPELLS_H

#include <stddef.h>

#include "core/common.h"
#include "game/panel.h"

/* the ticks left of spell slot n; -1 when the slot is empty or the spell does not run out */
int spell_ticks_left(int n);

/* the sixteenths of its length left of spell slot n, 0..16 (16: just cast, or one that does not
   run out); the icon fades by them */
int spell_sixteenths(int n);

/* ticks as the time shown under an icon: "0:45", "12:03", "1h05" (hours and minutes from an hour on);
   a started second counts as a whole one */
void spell_time_text(int ticks, char *buf, size_t size);

extern const Panel spells_panel; /* the active spells (modern) */

#endif
