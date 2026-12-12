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
 * CityAttackBrain: the monsters attacking the city (NSP_CITYATTACK).
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_SCRIPTED_CITY_ATTACK_CITY_ATTACK_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_SCRIPTED_CITY_ATTACK_CITY_ATTACK_BRAIN_H

#include "game/npc/brains/scripted_brain.h"

/* NSP_CITYATTACK: the monsters attacking the city (cityattack.cpp); the script is their way
   to the city, stop by stop, with a wait for midnight */
class CityAttackBrain final : public ScriptedBrain {
  public:
    int high(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_see(Npc npc, Character other) const override;

  private:
    int state(Npc npc) const override;
    void set_state(Npc npc, int state) const override;
    bool step(Npc npc, int state) const override;
};

#endif
