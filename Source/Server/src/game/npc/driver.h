/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* NPC driver helpers (driver.cpp) and the drivers' result codes */
#ifndef OPENMERC_DRIVER_H
#define OPENMERC_DRIVER_H

#include <vector>

#define ERR_NONE    0
#define ERR_SUCCESS 1 // operation finished, successfully
#define ERR_FAILED  2 // failed and will never succedd

/* (from the old funcs.h) */
int is_potion(int in);
int is_scroll(int in);
int is_unique(int in);
/* the item templates a player should have one of at most */
const std::vector<int> &unique_templates(void);

#endif
