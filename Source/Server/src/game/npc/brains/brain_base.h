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
 * BrainBase: the steps several brains take.
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_BRAIN_BASE_H
#define OPENMERC_NPC_BRAINS_BASE_BRAIN_BASE_H

#include "game/npc/brains/npc_brain.h"

/* the steps more than one brain takes (npc_brain.cpp); 1 = something to do was chosen */
class BrainBase : public NpcBrain {
  protected:
    ~BrainBase() = default;
    /* below 60% hit points: heal */
    static int heal_self(Npc npc);
    /* above 85% mana, with meditation: the spells on itself */
    static int spells_on_self(Npc npc);
    /* fighting co (none: an invisible attacker): stun, the spells on itself, curse, ghost,
       blast when its weapon can't hurt co */
    static int fight_spells(Npc npc, Character co);
    /* co is of another group and nearer than the current target (or there is none): attack co */
    static void take_closer_enemy(Npc npc, Character co);
};

#endif
