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
 * GenericBrain: the generic AI (npc.special 0).
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_GENERIC_GENERIC_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_GENERIC_GENERIC_BRAIN_H

#include "game/npc/brains/brain_base.h"

/* npc.special 0. Its state is the NPC's npc and npc_state fields (patrol stops, doors, lights, talk list, shout and help
   codes, the kill list enemies, timers, the graves it has searched). */
class GenericBrain final : public BrainBase {
  public:
    int high(Npc npc) const override;
    void low(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_did_kill(Npc npc, Character victim) const override;
    int on_see_kill(Npc npc, Character killer, Character victim) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_give(Npc npc, Character giver, int in, int money) const override;
    int on_see(Npc npc, Character other) const override;
    int on_died(Npc npc, Character killer) const override;
    int on_shout(Npc npc, Character shouter, int code, int x, int y) const override;
    int on_hit_me(Npc npc, Character other) const override;

  private:
    static bool fight_magic(Npc npc); /* here and not a plain function: it takes the brains' common steps */
};

#endif
