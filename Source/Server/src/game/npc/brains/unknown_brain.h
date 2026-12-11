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
