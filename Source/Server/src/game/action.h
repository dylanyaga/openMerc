/*
 * The misc actions: what a character does to the tile it faces (attack,
 * pick up, drop, give, use, bow, wave, use a skill). Each is a stateless
 * Action, found by the code the character's status2 holds while it acts
 * (the stored numbers below never change: they are in the records).
 *
 * start() begins it (Character::act_give() and the like call it): the
 * misc animation (status 160-191, act.cpp's motions) towards the tile in
 * front, status2 = its code; cerrno says when it couldn't. finish() is
 * what happens at the animation's last frame (act.cpp). follow() is the
 * NPC order for it (misc_action DR_*; npc/driver_generic.cpp, where
 * follow_orders() finds it by its order code).
 */
#ifndef OPENMERC_ACTION_H
#define OPENMERC_ACTION_H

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
};

/* the action with code (status2); nullptr for an unknown code */
const Action *action_by_code(int code);

/* the actions (act.cpp) */
class AttackAction final : public Action {
  public:
    constexpr AttackAction(int code_nr, int with_surround) : code(code_nr), surround(with_surround)
    {}
    void start(Character cn) const override;
    void finish(Character cn) const override;

  private:
    int code;
    int surround; /* 1: also hits those attacking it from the sides */
};
/* the misc actions that start the same way (act.cpp): not for a simple
   character, some not while it can't flee; each keeps its own order of the
   checks (can_flee() changes the character) */
class MiscAction : public Action {
  public:
    void start(Character cn) const final;

  protected:
    ~MiscAction() = default;
    /* its code (ACT_*) */
    virtual int code() const = 0;
    /* a simple character is refused before the error state is cleared */
    virtual bool simple_first() const
    {
        return true;
    }
    /* after clearing it, one that can't flee (or is simple) is refused */
    virtual bool needs_flee() const
    {
        return false;
    }
};

/* an NPC order that walks to its target and does it there
   (npc/driver_generic.cpp): done or failed ends the order */
class GoAction : public MiscAction {
  public:
    void follow(Character cn) const final;

  protected:
    /* one step with its targets (misc_target1/2): -1 failed, 0 on its way, 1 done */
    virtual int go(Character cn, int target1, int target2) const = 0;
    /* the order goes on after a result (using a mine wall: keep digging) */
    virtual bool keeps_at_it(int target1, int target2) const
    {
        return false;
    }
};

/* an NPC order to make a gesture: squared up to a straight facing first
   (npc/driver_generic.cpp) */
class GestureAction : public MiscAction {
  public:
    void follow(Character cn) const final;

  protected:
    virtual void gesture(Character cn) const = 0;
};

class PickupAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_PICKUP;
    }
    bool needs_flee() const override
    {
        return true;
    }
    int go(Character cn, int x, int y) const override;
};
class DropAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_DROP;
    }
    bool simple_first() const override
    {
        return false;
    }
    bool needs_flee() const override
    {
        return true;
    }
    int go(Character cn, int x, int y) const override;
};
class GiveAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_GIVE;
    }
    int go(Character cn, int target1, int) const override;
};
class UseAction final : public GoAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_USE;
    }
    bool simple_first() const override
    {
        return false;
    }
    bool needs_flee() const override
    {
        return true;
    }
    int go(Character cn, int x, int y) const override;
    bool keeps_at_it(int x, int y) const override;
};
class BowAction final : public GestureAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_BOW;
    }
    void gesture(Character cn) const override;
};
class WaveAction final : public GestureAction {
  public:
    void finish(Character cn) const override;

  protected:
    int code() const override
    {
        return ACT_WAVE;
    }
    void gesture(Character cn) const override;
};
class SkillAction final : public Action {
  public:
    void start(Character cn) const override;
    void finish(Character cn) const override;
};

#endif
