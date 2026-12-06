/*
 * ScriptedBrain's low() (game/npc/brains/base/scripted/scripted_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/base/scripted/scripted_brain.h"

void ScriptedBrain::low(Npc npc) const
{
    if (!ready(npc)) {
        return;
    }
    if (step(npc, state(npc))) {
        set_state(npc, state(npc) + 1);
    }
}
