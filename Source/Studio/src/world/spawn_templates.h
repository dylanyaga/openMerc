/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The character templates the server hard-codes as what an item spawns (Server/src/core/numbers.h CT_*; a test reads
   that file), and the pentagram's rule for which of them a level calls up (spawn_penta_enemy, item_pentagram.cpp). */
#ifndef STUDIO_SPAWN_TEMPLATES_H
#define STUDIO_SPAWN_TEMPLATES_H

#include <vector>

inline constexpr int CT_UNDEAD = 328;       /* what a grave spawns */
inline constexpr int CT_SPIDER1ST = 390;    /* 390-392: what a spider web spawns */
inline constexpr int CT_PENTA1ST = 364;     /* pentagram enemies, levels 0-17 */
inline constexpr int CT_PENTAICE1ST = 538;  /* levels 18-22 */
inline constexpr int CT_PENTATOP1ST = 1094; /* level 22 and up */
inline constexpr int CT_GREENLING1ST = 553; /* greenlings, by green ball kind */

/* the character templates a pentagram of this level can spawn (the server picks one of them at random), ascending */
std::vector<int> penta_enemies(int level);
/* the experience a player gets for solving the quest from the pentagram with this number */
int penta_bonus(int number);

#endif
