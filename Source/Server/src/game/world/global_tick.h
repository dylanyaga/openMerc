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
 * GlobalTick (game().global_tick): the time of day, once a tick
 * (Game::tick_world). Each tick moves globals()->mdtime on by one; a
 * game day is 24 hours of 3600 ticks (80 minutes), a year 300 days. A
 * new day pays the depots' rent and runs the daily rules (a player with
 * more than one unique item loses luck, others win it back; the day's
 * shut-up/no-description/kicked flags end). Daylight (dlight) follows the
 * hour, and the moon (newmoon, fullmoon, the night's light) a 28-day cycle.
 */
#ifndef OPENMERC_GLOBAL_TICK_H
#define OPENMERC_GLOBAL_TICK_H

class GlobalTick {
  public:
    void tick(void);

  private:
    void pay_rent(void);
    void daily_rules(void);
};

#endif
