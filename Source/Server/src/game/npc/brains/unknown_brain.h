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
 * UnknownBrain: for an NPD_SPECIAL number nobody knows: logged, nothing done.
 */
#ifndef OPENMERC_NPC_BRAINS_UNKNOWN_UNKNOWN_BRAIN_H
#define OPENMERC_NPC_BRAINS_UNKNOWN_UNKNOWN_BRAIN_H

#include "game/npc/brains/npc_brain.h"

/* an NPD_SPECIAL number nobody knows: logged, nothing done */
class UnknownBrain final : public NpcBrain {
  public:
    int high(Npc npc) const override;
    void low(Npc npc) const override;
    int msg(Npc npc, int, int, int, int, int) const override;
};

#endif
