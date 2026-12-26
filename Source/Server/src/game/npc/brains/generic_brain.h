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
 * GenericBrain: the generic AI (npc.special 0).
 */
#ifndef OPENMERC_NPC_BRAINS_BASE_GENERIC_GENERIC_BRAIN_H
#define OPENMERC_NPC_BRAINS_BASE_GENERIC_GENERIC_BRAIN_H

#include "game/npc/brains/brain_base.h"

/* npc.special 0: driver.cpp (was npc_driver_high, npc_driver_low, npc_msg).
   Its state is the NPC's npc and npc_state fields
   (patrol stops, doors, lights, talk list, shout and help codes, the
   kill list enemies, timers); text[9] holds the graves it has
   searched (ints, newest first). */
class GenericBrain final : public BrainBase {
  public:
    int high(Npc npc) const override;
    void low(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_did_kill(Npc npc, Character victim) const override;
    int on_see_kill(Npc npc, Character killer, Character victim) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_give(Npc npc, Character giver, int in, int money) const override;
    int on_see(Npc npc, Character other) const override;
    int on_died(Npc npc, Character killer) const override;
    int on_shout(Npc npc, Character shouter, int code, int x, int y) const override;
    int on_hit_me(Npc npc, Character other) const override;

  private:
    /* the steps of high(), in order; 1 = something to do was chosen */
    static void end_panic(Npc npc);
    static int self_destruct(Npc npc);
    static int companion_timeout(Npc npc);
    static void dispose_garbage(Npc npc);
    static void set_pace(Npc npc);
    static int make_light(Npc npc);
    static int protect_master(Npc npc);
    static int help_friend(Npc npc);
    static int fight_magic(Npc npc);
    static int panic_walk(Npc npc);
    static int follow(Npc npc);
    static int look_around(Npc npc);

    /* the steps of low(), in order; 1 = something to do was found */
    static void count_frustration(Npc npc);
    static int loot_graves(Npc npc);
    static int answer_shout(Npc npc);
    static int seek_enemy(Npc npc);
    static int rest_when_hurt(Npc npc);
    static int close_doors(Npc npc);
    static int light_lamps(Npc npc);
    static int patrol(Npc npc);
    static int random_walk(Npc npc);
    static int go_to_rest(Npc npc);
    static void forget_greetings(Npc npc);
    static void shiva_summons(Npc npc);
    static void summon_monsters(Npc npc, int count);

    /* the parts msg()'s handlers share */
    static int gotattack(Npc npc, Character attacker, int dam);
    static int killed(Npc npc, Character killer, Character victim);
    static int seeattack(Npc npc, Character attacker, Character victim);
    /* it saw attacker hit or miss victim: the same reaction */
    int seefight(Npc npc, Character attacker, Character victim) const;

    /* helpers only the generic brain uses (were npc_can_spell, npc_quaff_potion, shiva_activate_candle,
       npc_can_wear_item, npc_item_value,
       npc_want_item, npc_equip_item, npc_loot_grave,
       npc_already_searched_grave, npc_add_searched_grave, npc_grave_logic) */
    static int can_spell(Character caster, Character target, int spell);
    static int quaff_potion(Npc npc, int itemp, int stemp);
    static int relight_candle(Npc npc, int in);
    /* nothing goes into the left hand (slot n) under a two-handed weapon */
    static bool left_hand_blocked(Npc npc, int n);
    static int free_backpack_slots(Npc npc);
    static int can_wear(Npc npc, int in);
    static int item_value(int in);
    static int want_item(Npc npc, int in);
    /* wears in where it fits and beats what is worn there (a two-handed
       weapon also puts the left hand's item into the backpack; nothing goes
       into the left hand under one) */
    static int equip_item(Npc npc, int in);
    static int loot_grave(Npc npc, int in);
    static int searched_grave(Npc npc, int in);
    static void remember_grave(Npc npc, int in);
    static int find_grave(Npc npc);
};

#endif
