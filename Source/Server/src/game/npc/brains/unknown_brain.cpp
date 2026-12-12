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
 * UnknownBrain (game/npc/brains/unknown_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/unknown_brain.h"
#include "app/game_log.h"

int UnknownBrain::high(Npc npc) const
{
    chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
    return 0;
}

void UnknownBrain::low(Npc npc) const
{
    chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
}

int UnknownBrain::msg(Npc npc, int, int, int, int, int) const
{
    chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
    return 0;
}
