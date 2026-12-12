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
 * ScriptedBrain's low() (game/npc/brains/scripted_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/scripted_brain.h"

void ScriptedBrain::low(Npc npc) const
{
    if (!ready(npc)) {
        return;
    }
    if (step(npc, state(npc))) {
        set_state(npc, state(npc) + 1);
    }
}
