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
 * MalteBrain: Malte, the prisoner (NSP_MALTE).
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_SCRIPTED_MALTE_MALTE_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_SCRIPTED_MALTE_MALTE_BRAIN_H

#include "game/npc/brains/scripted_brain.h"

/* NSP_MALTE: Malte, the prisoner (npc_malte.cpp); the script is his farewell once freed, a line
   at a time with a wait after each */
class MalteBrain final : public ScriptedBrain {
  public:
    int high(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;

  private:
    bool ready(Npc npc) const override;
    int state(Npc npc) const override;
    void set_state(Npc npc, int state) const override;
    bool step(Npc npc, int state) const override;
};

#endif
