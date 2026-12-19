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
 * NpcSight: what an NPC with an npc.special_sub slot does first when it sees
 * someone; npc_sight(nr) finds it (npc_sight.cpp's table).
 */
#ifndef OPENMERC_NPC_SIGHTS_NPC_SIGHT_H
#define OPENMERC_NPC_SIGHTS_NPC_SIGHT_H

class Character;
class Npc;

/* npc.special_sub: when the NPC sees co; 1 = handled (the generic reaction
   is skipped). Sub-drivers that are only checked as a property elsewhere
   (NSS_SHIVA, NSS_FLAME, NSS_UNIQUEWARN) have none. */
class NpcSight {
  public:
    virtual int see(Npc npc, Character co) const = 0;

  protected:
    ~NpcSight() = default;
};

/* nullptr for none, for a property-only sub-driver and an unknown number */
const NpcSight *npc_sight(int nr);

#endif
