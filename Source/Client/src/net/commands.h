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
 * What the client tells the server: one typed sender per command. The world
 * actions (move, pick up, drop, use, turn, look, attack, give, mode, reset,
 * exit, the tick count) are framed messages; the rest are still 16-byte
 * packets (the rest zero). The senders
 * the player triggers with a click also play the click sound; the `_quiet`
 * ones (the client's own: autowalk, refreshes, the tick count) do not.
 * client().commands.
 */
#ifndef OPENMERC_CLIENT_COMMANDS_H
#define OPENMERC_CLIENT_COMMANDS_H

#include "Common/proto/gen/merc.pb.h"

/* CL_CMD_INV's first field: what the click does with a backpack slot or a
   worn place (worn places are 0..19 as the server numbers them) */
enum class InvAction : int {
    BackpackSwap = 0, /* hand <-> backpack slot */
    WornSwap = 1,     /* hand <-> worn place */
    TakeMoney = 2,    /* money from the purse onto the cursor */
    WornUse = 5,      /* use the hand's item on the worn item, or on the character */
    BackpackUse = 6,  /* the same with a backpack slot */
    WornLook = 7,     /* look at a worn item */
};

class Commands {
  public:
    void mode(int speed);      /* 0 slow, 1 normal, 2 fast */
    void reset(void);          /* stop what you are doing */
    void exit_game(void);      /* leave (cmd_exit) */
    void move(int x, int y);   /* walk to a tile */
    void pickup(int x, int y); /* take the item on a tile */
    void drop(int x, int y);   /* drop what is in the hand on a tile */
    void use(int x, int y);    /* use the item on a tile */
    void turn(int x, int y);   /* turn towards a tile */
    void look_item(int x, int y);
    void attack(int co);
    void give(int co); /* give what is in the hand */
    void look(int co);
    void shop(int co, int slot);                 /* buy (slot < MAXSHOP) or sell (MAXSHOP + backpack slot) */
    void stat(int which, int times);             /* raise an attribute, hp, endurance, mana or skill */
    void skill(int skill, int co, int strength); /* cast or use a skill on a character */
    void inv(InvAction what, int slot, int co);
    void inv_look(int slot, int co); /* look at a backpack slot */

    void move_quiet(int x, int y); /* the autowalk's step */
    void look_quiet(int co);       /* the open shop's refresh */
    void autolook(int co);         /* the name of a character the client sees */
    void ctick(int ticker);        /* the client's tick count, every 16 ticks */

    void say(const char *text); /* a chat line: 8 pieces of 15 characters (text has 120) */

  private:
    void post(const merc_Envelope &message, bool click);
    void tile_action(pb_size_t tag, int x, int y, bool click);
    void character_action(pb_size_t tag, int co, bool click);
    void look_at(pb_size_t tag, int co, bool click);
    void at(int code, int x, int y, bool click);
    void one(int code, int v, bool click);
    void three(int code, int a, int b, int c, bool click);
    static void click_sound(void);
};

#endif
