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
 * The character templates (their numbers in content/char_templates/) that items call up by the server's code, not by a
 * number in their data: shared by the server and Studio, which says what an item will call up. The other templates the
 * server's code names are in its core/numbers.h.
 */
#ifndef OPENMERC_COMMON_SPAWN_NUMBERS_H
#define OPENMERC_COMMON_SPAWN_NUMBERS_H

inline constexpr int CT_UNDEAD = 328;    /* what a grave spawns; also the solver of lab 5 */
inline constexpr int CT_PENTA1ST = 364;  /* pentagram enemies, levels 0-17 (Grolms, Gargoyles); the arena's monsters */
inline constexpr int CT_SPIDER1ST = 390; /* 390-392: spiders guarding a web */
inline constexpr int CT_PENTAICE1ST = 538;  /* pentagram enemies, levels 18-22 (Ice Gargoyles) */
inline constexpr int CT_GREENLING1ST = 553; /* greenlings, by green ball kind */
inline constexpr int CT_PENTATOP1ST = 1094; /* pentagram enemies, level 22 and up (Sea Golems, Spider Queen) */

#endif
