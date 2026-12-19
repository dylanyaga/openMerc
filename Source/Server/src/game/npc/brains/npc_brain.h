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
 * How an NPC thinks: every NPC has one NpcBrain, a stateless object chosen
 * by its npc.special slot (core/npc_special.h): the generic AI (generic_brain.*)
 * for 0, a special brain (stunrun_brain.*, city_attack_brain.*,
 * malte_brain.*) for an NSP_ number, and for an unknown number one that
 * logs it and does nothing (unknown_brain.*). npc_brain(c) finds it
 * (npc_brain.cpp's table). The brain's state is the NPC's data[] slots (the
 * layout at the top of game/npc/driver.cpp). Independently, an NPC whose
 * npc.special_sub slot is set may have an NpcSight (game/npc/sights/).
 *
 * Adding a brain: a class in its own files here, derived from the brain
 * whose behaviour it extends, and its NSP_ number's row in npc_brain.cpp.
 */
#ifndef OPENMERC_NPC_BRAINS_NPC_BRAIN_H
#define OPENMERC_NPC_BRAINS_NPC_BRAIN_H

class Character;
class Npc;
class Item;

class NpcBrain {
  public:
    /* every tick, before the NPC's actions are carried out (Character::follow_orders) */
    virtual int high(Npc npc) const = 0;
    /* when the NPC has nothing to do */
    virtual void low(Npc npc) const = 0;
    /* an NT_ message (messages.cpp: Character::notify); 1 = handled, the
       default reaction (fighting back) is skipped. By default it calls the
       handler below for the type (npc_brain.cpp) and logs an unknown one. */
    virtual int msg(Npc npc, int type, int dat1, int dat2, int dat3, int dat4) const;

    /* the handlers, one per NT_ message; each returns 1 when handled. A
       brain overrides those it reacts to; the rest do nothing (0). */
    /* NT_GOTHIT: attacker hit npc for damage points (0 for a spell) */
    virtual int on_got_hit(Npc npc, Character attacker, int damage) const;
    /* NT_GOTMISS: attacker attacked npc and missed */
    virtual int on_got_miss(Npc npc, Character attacker) const;
    /* NT_DIDHIT: npc hit victim for damage points (0 for a spell) */
    virtual int on_did_hit(Npc npc, Character victim, int damage) const;
    /* NT_DIDMISS: npc attacked victim and missed */
    virtual int on_did_miss(Npc npc, Character victim) const;
    /* NT_DIDKILL: npc killed victim */
    virtual int on_did_kill(Npc npc, Character victim) const;
    /* NT_GOTEXP: npc got experience points */
    virtual int on_got_exp(Npc npc, int exp) const;
    /* NT_SEEKILL: npc saw killer kill victim */
    virtual int on_see_kill(Npc npc, Character killer, Character victim) const;
    /* NT_SEEHIT: npc saw attacker hit victim */
    virtual int on_see_hit(Npc npc, Character attacker, Character victim) const;
    /* NT_SEEMISS: npc saw attacker miss victim */
    virtual int on_see_miss(Npc npc, Character attacker, Character victim) const;
    /* NT_GIVE: giver gave npc item in (0 for money) and money */
    virtual int on_give(Npc npc, Character giver, int in, int money) const;
    /* NT_SEE: npc saw other act */
    virtual int on_see(Npc npc, Character other) const;
    /* NT_DIED: npc died, by killer */
    virtual int on_died(Npc npc, Character killer) const;
    /* NT_SHOUT: shouter called for help with code from x, y */
    virtual int on_shout(Npc npc, Character shouter, int code, int x, int y) const;
    /* NT_HITME: other stepped on or used something that tells npc */
    virtual int on_hit_me(Npc npc, Character other) const;

  protected:
    ~NpcBrain() = default;
};

/* the brain for npc's npc.special slot */
const NpcBrain &npc_brain(Character npc);
/* by number: the generic brain for NSP_NONE, one that logs for an unknown number */
const NpcBrain &npc_brain(int nr);

#endif
