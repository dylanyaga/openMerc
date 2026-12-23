/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The pentagram's rule for which character templates a level calls up (the server's spawn_penta_enemy,
   item_pentagram.cpp). */
#ifndef STUDIO_SPAWN_TEMPLATES_H
#define STUDIO_SPAWN_TEMPLATES_H

#include <vector>
#include "Common/spawn_numbers.h"

/* the character templates a pentagram of this level can spawn (the server picks one of them at random), ascending */
std::vector<int> penta_enemies(int level);
/* the experience a player gets for solving the quest from the pentagram with this number */
int penta_bonus(int number);

#endif
