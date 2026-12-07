/*
 * The NPC orders: what a character keeps doing tick after tick from its
 * misc_action code (DR_*, gendefs.h; targets in misc_target1/2) once no
 * use, skill, goto or attack comes first (Character::follow_orders(),
 * npc/driver_generic.cpp). Each code has a stateless Order, found by
 * order_by_code(); the codes are stored in the records and sent to the
 * client, so they never change.
 *
 * run() is one tick: follow(), timed as the order's profiler task. Most
 * orders follow a misc action (ActionOrder: drop, pick up, give, use, bow,
 * wave); IdleOrder lets an NPC's brain choose, TurnOrder faces a spot,
 * BuildOrder (the build codes) does nothing.
 *
 * One class per file, each in its own folder inside its parent's (idle/,
 * turn/, build/, action/, action/drop/, ...).
 */
#ifndef OPENMERC_NPC_ORDERS_ORDER_H
#define OPENMERC_NPC_ORDERS_ORDER_H

class Character;

class Order {
  public:
    /* one tick of the order: follow(), timed as task() unless that is 0 */
    void run(Character c) const;

  protected:
    ~Order() = default;
    virtual void follow(Character c) const = 0;
    /* the profiler task it counts as (app/profiler.cpp); 0: not timed here */
    virtual int task() const
    {
        return 0;
    }
};

/* the order with code (misc_action); nullptr for an unknown code */
const Order *order_by_code(int code);

#endif
