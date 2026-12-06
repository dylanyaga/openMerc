/*
 * How an NPC thinks: every NPC has one NpcBrain, a stateless object chosen
 * by its NPD_SPECIAL slot (chardata.h): the generic AI (driver.cpp) for 0,
 * a special brain (stunrun.cpp, cityattack.cpp, npc_malte.cpp) for an NSP_
 * number, and for an unknown number one that logs it and does nothing.
 * npc_brain(c) finds it (npc_brain.cpp's table). The brain's state is the
 * NPC's data[] slots (the layout at the top of driver.cpp).
 *
 * Independently, an NPC whose NPD_SPECIALSUB slot is set may have an
 * NpcSight that reacts first when the generic brain sees someone.
 *
 * Adding a brain: declare it here, define its methods in its own file and
 * give its NSP_ number a row in npc_brain.cpp.
 */
#ifndef OPENMERC_NPC_BRAIN_H
#define OPENMERC_NPC_BRAIN_H

class Character;
class Npc;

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

/* the steps more than one brain takes (npc_brain.cpp); 1 = something to do was chosen */
class BrainBase : public NpcBrain {
  protected:
    ~BrainBase() = default;
    /* below 60% hit points: heal */
    static int heal_self(Npc npc);
    /* above 85% mana, with meditation: the spells on itself */
    static int spells_on_self(Npc npc);
    /* fighting co (none: an invisible attacker): stun, the spells on itself, curse, ghost,
       blast when its weapon can't hurt co */
    static int fight_spells(Npc npc, Character co);
    /* co is of another group and nearer than the current target (or there is none): attack co */
    static void take_closer_enemy(Npc npc, Character co);
};

/* a brain whose low() is a script: when ready, the step of its state; a done step moves to the next state */
class ScriptedBrain : public BrainBase {
  public:
    void low(Npc npc) const final;

  protected:
    ~ScriptedBrain() = default;
    /* whether the next step may run now */
    virtual bool ready(Npc) const
    {
        return true;
    }
    virtual int state(Npc npc) const = 0;
    virtual void set_state(Npc npc, int state) const = 0;
    /* the step of this state; true: done, on to the next state */
    virtual bool step(Npc npc, int state) const = 0;
};

/* NPD_SPECIAL 0: driver.cpp (was npc_driver_high, npc_driver_low, npc_msg).
   Its state is the NPC's data[] slots named NPD_ in core/chardata.h
   (patrol stops, doors, lights, talk list, shout and help codes, the
   kill list CHD_ENEMY1ST..ZZZ, timers); text[9] holds the graves it has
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

    /* the parts msg()'s handlers share */
    static int gotattack(Npc npc, Character attacker, int dam);
    static int killed(Npc npc, Character killer, Character victim);
    static int seeattack(Npc npc, Character attacker, Character victim);
    /* it saw attacker hit or miss victim: the same reaction */
    int seefight(Npc npc, Character attacker, Character victim) const;

    /* helpers only the generic brain uses (were npc_can_spell, npc_quaff_potion, shiva_activate_candle,
       npc_check_placement, npc_can_wear_item, npc_item_value,
       npc_want_item, npc_equip_item, npc_loot_grave,
       npc_already_searched_grave, npc_add_searched_grave, npc_grave_logic) */
    static int can_spell(Character caster, Character target, int spell);
    static int quaff_potion(Npc npc, int itemp, int stemp);
    static int relight_candle(Npc npc, int in);
    static int fits_placement(int in, int n);
    static int can_wear(Npc npc, int in);
    static int item_value(int in);
    static int want_item(Npc npc, int in);
    static int equip_item(Npc npc, int in);
    static int loot_grave(Npc npc, int in);
    static int searched_grave(Npc npc, int in);
    static void remember_grave(Npc npc, int in);
    static int find_grave(Npc npc);
};

/* NSP_STUNRUN: Grolmy (stunrun.cpp) */
class StunrunBrain final : public NpcBrain {
  public:
    int high(Npc npc) const override;
    void low(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_see(Npc npc, Character other) const override;
};

/* NSP_CITYATTACK: the monsters attacking the city (cityattack.cpp); the script is their way
   to the city, stop by stop, with a wait for midnight */
class CityAttackBrain final : public ScriptedBrain {
  public:
    int high(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;
    int on_see_hit(Npc npc, Character attacker, Character victim) const override;
    int on_see_miss(Npc npc, Character attacker, Character victim) const override;
    int on_see(Npc npc, Character other) const override;

  private:
    int state(Npc npc) const override;
    void set_state(Npc npc, int state) const override;
    bool step(Npc npc, int state) const override;
};

/* NSP_MALTE: Malte, the prisoner (npc_malte.cpp); the script is his farewell once freed, a line
   at a time with a wait after each */
class MalteBrain final : public ScriptedBrain {
  public:
    int high(Npc npc) const override;
    int on_got_hit(Npc npc, Character attacker, int damage) const override;
    int on_got_miss(Npc npc, Character attacker) const override;

  private:
    bool ready(Npc npc) const override;
    int state(Npc npc) const override;
    void set_state(Npc npc, int state) const override;
    bool step(Npc npc, int state) const override;
};

/* NPD_SPECIALSUB: when the NPC sees co; 1 = handled (the generic reaction
   is skipped). Sub-drivers that are only checked as a property elsewhere
   (NSS_SHIVA, NSS_FLAME, NSS_UNIQUEWARN) have none. */
class NpcSight {
  public:
    virtual int see(Npc npc, Character co) const = 0;

  protected:
    ~NpcSight() = default;
};

/* NSS_OUTPOSTGUARD and NSS_CITYGUARD: shout when monsters approach the
   outpost or the city (driver.cpp, was npc_cityguard_see) */
class CityGuardSight final : public NpcSight {
  public:
    constexpr explicit CityGuardSight(int in_city) : city(in_city)
    {}
    int see(Npc npc, Character co) const override;

  private:
    int city; /* 0 = the outpost, 1 = the city */
};

/* the brain for npc's NPD_SPECIAL slot */
const NpcBrain &npc_brain(Character npc);
/* by number: the generic brain for NSP_NONE, one that logs for an unknown number */
const NpcBrain &npc_brain(int nr);
/* nullptr for none, for a property-only sub-driver and an unknown number */
const NpcSight *npc_sight(int nr);

#endif
