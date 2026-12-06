/*
 * UnknownBrain (game/npc/brains/unknown/unknown_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/unknown/unknown_brain.h"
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
