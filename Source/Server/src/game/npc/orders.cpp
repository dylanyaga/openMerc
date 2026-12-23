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
 * The orders and the table of them by code (game/npc/orders.h).
 */
#include <stdio.h>
#include <string.h>
#include "core/server.h"
#include "game/world/direction.h"
#include "game/npc/orders.h"
#include "app/game.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "game/npc/brains/npc_brain.h"

namespace {

/* DR_IDLE: no order; an NPC's brain chooses what to do (its low()), a
   player or usurped character waits. It times the brain itself (task 27,
   npc_driver), only for an NPC. */
void idle_follow(Character c)
{
    if (c.is_played()) {
        return;
    }
    unsigned long long prof = game().profiler.start();
    if (Npc npc = c.as_npc()) { /* bodies don't act: always one */
        npc_brain(npc).low(npc);
    }
    game().profiler.stop(27, prof);
}

/* DR_TURN: face the spot (misc_target1/2), then the order ends; no
   direction to it (its own tile) fails */
void turn_follow(Character c)
{
    int dir = direction_of(c->misc_target1 - c->x, c->misc_target2 - c->y);
    if (dir == c->dir) {
        c->misc_action = DR_IDLE;
        c->last_action = ERR_SUCCESS;
    } else if (dir != -1) {
        c.act_turn(dir);
    } else {
        c->last_action = ERR_FAILED;
    }
}

/* the build codes only say which build mode a builder's clicks are in
   (command_parser.cpp); as an order they do nothing */
void build_follow(Character)
{}

/* a misc action's follow() (game/actions/action.h): go there, face it,
   start it */
template <int Act> void follow_action(Character c)
{
    action_by_code(Act)->follow(c);
}

const Order idle_order{.follow = idle_follow};
const Order drop_order{.follow = follow_action<ACT_DROP>, .task = 28};     /* drv_dropto */
const Order pickup_order{.follow = follow_action<ACT_PICKUP>, .task = 29}; /* drv_pickup */
const Order give_order{.follow = follow_action<ACT_GIVE>, .task = 30};     /* drv_give */
const Order use_order{.follow = follow_action<ACT_USE>, .task = 31};       /* drv_use, again and again at a mine wall */
const Order bow_order{.follow = follow_action<ACT_BOW>, .task = 32};       /* drv_bow */
const Order wave_order{.follow = follow_action<ACT_WAVE>, .task = 33};     /* drv_wave */
const Order turn_order{.follow = turn_follow, .task = 34};                 /* drv_turn */
const Order build_order{.follow = build_follow};

/* by code (misc_action, DR_*); the three build codes share one */
const Order *const orders[] = {&idle_order, &drop_order, &pickup_order, &give_order,  &use_order,  &bow_order,
                               &wave_order, &turn_order, &build_order,  &build_order, &build_order};
static_assert(DR_IDLE == 0 && DR_DROP == 1 && DR_PICKUP == 2 && DR_GIVE == 3 && DR_USE == 4 && DR_BOW == 5 &&
                      DR_WAVE == 6 && DR_TURN == 7 && DR_SINGLEBUILD == 8 && DR_AREABUILD1 == 9 && DR_AREABUILD2 == 10,
              "orders[] follows the DR_ codes");

} // namespace

void Order::run(Character c) const
{
    if (int t = task) {
        unsigned long long prof = game().profiler.start();
        follow(c);
        game().profiler.stop(t, prof);
    } else {
        follow(c);
    }
}

const Order *order_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(orders) ? orders[code] : nullptr;
}
