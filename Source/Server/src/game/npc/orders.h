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
 * The NPC orders: what a character keeps doing tick after tick from its
 * misc_action code (DR_*, gendefs.h; targets in misc_target1/2) once no
 * use, skill, goto or attack comes first (Character::follow_orders(),
 * npc/driver_generic.cpp). Each code has an Order value (orders.cpp), found
 * by order_by_code(); the codes are stored in the records and sent to the
 * client, so they never change. Most orders follow a misc action (drop,
 * pick up, give, use, bow, wave).
 */
#ifndef OPENMERC_NPC_ORDERS_H
#define OPENMERC_NPC_ORDERS_H

class Character;

struct Order {
    /* one tick of the order */
    void (*follow)(Character c);
    /* the profiler task it counts as (app/profiler.cpp); 0: not timed here */
    int task = 0;
    /* follow(), timed as task unless that is 0 */
    void run(Character c) const;
};

/* the order with code (misc_action); nullptr for an unknown code */
const Order *order_by_code(int code);

#endif
