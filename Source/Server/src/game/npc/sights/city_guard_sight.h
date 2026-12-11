/*
 * CityGuardSight: the outpost's and the city's guards.
 */
#ifndef OPENMERC_NPC_SIGHTS_CITY_GUARD_CITY_GUARD_SIGHT_H
#define OPENMERC_NPC_SIGHTS_CITY_GUARD_CITY_GUARD_SIGHT_H

#include "game/npc/sights/npc_sight.h"

/* NSS_OUTPOSTGUARD and NSS_CITYGUARD: shout when monsters approach the
   outpost or the city (driver.cpp, was npc_cityguard_see) */
class CityGuardSight final : public NpcSight {
  public:
    constexpr explicit CityGuardSight(int in_city) : city(in_city)
    {}
    int see(Npc npc, Character co) const override;

  private:
    int city; /* 0 = the outpost, 1 = the city */
};

#endif
