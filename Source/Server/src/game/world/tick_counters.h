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
 * The tick's own bookkeeping, two small parts of the Game:
 *
 * CommandStats (game().command_stats) counts the client commands by their
 * first byte as plr_cmd (tick.cpp) gets them; the god command #pktcl logs
 * the common ones (log()).
 *
 * TickCounters (game().tick_counters) holds the counters tick.cpp keeps
 * from one tick to the next:
 *  - cycle(): 0..19, one step a tick: which column of act.cpp's speed
 *    tables applies this tick; players get it in the login result.
 *  - next_to_wake(): every 64 ticks one character is woken (CHD_AWAKE),
 *    in number order 1..MAXCHARS-1 and round again.
 *  - advance(), at the end of every tick: the cycle moves on, and every 18
 *    ticks the CPU time used since the last time becomes the server load
 *    (globals()->load, load_avg). The simulation's CPU clock stands
 *    still, so a simulation never sets them.
 */
#ifndef OPENMERC_TICK_COUNTERS_H
#define OPENMERC_TICK_COUNTERS_H

class CommandStats {
  public:
    /* one command came in */
    void count(unsigned char cmd)
    {
        counts[cmd]++;
    }
    /* log each command type that came in more than a sixteenth as often as
       the most common one: count and share of all */
    void log(void) const;

  private:
    unsigned int counts[256] = {}; /* by command byte (CL_CMD_CTICK is 255) */
};

class TickCounters {
  public:
    int cycle(void) const
    {
        return ctick;
    }
    /* the character to wake now (advances the turn) */
    int next_to_wake(void);
    /* the end of a tick */
    void advance(void);

  private:
    int ctick = 0;  /* 0..19 */
    int cltick = 0; /* 0..17: ticks since the load was last measured */
    int cl = 0;     /* the CPU time then (1/100 s), 0 = not yet */
    int wakeup = 1; /* the next character to wake */
};

#endif
