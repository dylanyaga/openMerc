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
 * Evil NPCs loot graves when the gods allow it (GF_LOOTING; looting.cpp).
 */
#ifndef OPENMERC_NPC_LOOTING_H
#define OPENMERC_NPC_LOOTING_H

class Npc;

/* true: it found a grave it had not searched yet, and goes there or took something */
bool loot_graves(Npc npc);

#endif
