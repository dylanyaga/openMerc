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
 * The misc actions: what a character does to the tile it faces (attack,
 * pick up, drop, give, use, bow, wave, use a skill). Each is a stateless
 * Action (action.cpp), found by the code the character's status2 holds
 * while it acts (the stored numbers below never change: they are in the
 * records).
 *
 * start() begins it (Character::act_give() and the like call it): the
 * misc animation (status 160-191, game/motions/motion.h) towards the tile
 * in front, status2 = its code; cerrno says when it couldn't. finish() is
 * what happens at the animation's last frame (MiscMotion::end() calls it).
 * follow() is the NPC order for it (misc_action DR_*, game/npc/orders.h).
 */
#ifndef OPENMERC_ACTIONS_ACTION_H
#define OPENMERC_ACTIONS_ACTION_H

class Character;

/* a misc action's code (status2) */
enum ActionCode {
    ACT_ATTACK = 0,
    ACT_PICKUP = 1,
    ACT_DROP = 2,
    ACT_GIVE = 3,
    ACT_USE = 4,
    ACT_ATTACK_SURROUND = 5, /* an attack that also hits the attackers around */
    ACT_ATTACK_OTHER = 6,    /* an attack (its own animation, like ACT_ATTACK otherwise) */
    ACT_BOW = 7,
    ACT_WAVE = 8,
    ACT_SKILL = 9,
};

class Action {
  public:
    virtual void start(Character cn) const = 0;
    virtual void finish(Character cn) const = 0;
    /* one tick of the NPC order for it (misc_action; its targets in
       misc_target1/2): go there, face it, start it, and end the order when
       done or impossible; nothing for an action that is no order */
    virtual void follow(Character cn) const;

  protected:
    ~Action() = default;
    /* the misc animation (status 160-191) towards the tile in front, status2 =
       what: the four straight facings only, not off the map (was start_misc) */
    static void start_toward_front(Character cn, int what);
};

/* the action with code (status2); nullptr for an unknown code */
const Action *action_by_code(int code);

#endif
