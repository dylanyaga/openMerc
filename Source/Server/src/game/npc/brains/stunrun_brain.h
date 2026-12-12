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
 * StunrunBrain: Grolmy (NSP_STUNRUN).
 */
#ifndef OPENMERC_NPC_BRAINS_STUNRUN_STUNRUN_BRAIN_H
#define OPENMERC_NPC_BRAINS_STUNRUN_STUNRUN_BRAIN_H

#include "game/npc/brains/npc_brain.h"

/* NSP_STUNRUN: Grolmy (stunrun.cpp) */
class StunrunBrain final : public NpcBrain {
  public:
    int high(Npc npc) const override;
    void low(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_see(Npc npc, Character other) const override;
};

#endif
