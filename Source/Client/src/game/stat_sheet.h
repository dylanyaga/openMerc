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
 * What the Stats window lists and what raising it costs: the attributes,
 * hitpoints, endurance and mana, then the skills, the learned ones first. Each
 * is a stat with a number, the one the server's Stat command takes, whatever
 * row it stands in. Points put into a stat are kept here until Update sends
 * them. No drawing (stats_view.cpp) and no mouse (stats.cpp). client().stats.
 */
#ifndef OPENMERC_CLIENT_STAT_SHEET_H
#define OPENMERC_CLIENT_STAT_SHEET_H

#include "Common/sizes.h"
#include "Common/skill_table.h"

/* the stats' numbers: 0..4 the attributes (AT_*), then these, then STAT_SKILL + the skill's number */
inline constexpr int STAT_HP = MAXATTRIB;
inline constexpr int STAT_END = STAT_HP + 1;
inline constexpr int STAT_MANA = STAT_HP + 2;
inline constexpr int STAT_SKILL = STAT_HP + 3;
inline constexpr int STATS = STAT_SKILL + MAXSKILL;

class StatSheet {
  public:
    static constexpr int NEVER = 1 << 30; /* the cost of what cannot be raised any further */

    StatSheet(void);

    /* the skill at a place of the list */
    const SkillRow &skill(int place) const
    {
        return skill_table[order_[place]];
    }
    /* the skills in order again (after one has changed): learned before unlearned, by sort key, then by name */
    void sort(void);
    /* how many skills are learned, and how many of those are spells (they come last) */
    int learned(int *spells) const;

    /* the stat in row n of the window, the skill list scrolled down by so many rows */
    int in_row(int n, int scrolled) const
    {
        return n < STAT_SKILL ? n : STAT_SKILL + skill(n - STAT_SKILL + scrolled).nr;
    }

    static const char *name(int stat);
    /* the bare value (0 = a skill not learned) and the total one, each with the points put in */
    int bare(int stat) const;
    int total(int stat) const;
    int raised(int stat) const
    {
        return raised_[stat];
    }
    /* what the next point costs, NEVER at the race's maximum; the points not spent yet */
    int cost(int stat) const;
    int points_left(void) const;

    void raise(int stat); /* one point more, if it can be paid */
    void lower(int stat); /* one of the points put in back */
    void send(void);      /* Update: the server is told, nothing is put in any more */

  private:
    int order_[MAXSKILL]; /* the skill's number at each place of the list */
    int raised_[STATS] = {};
    int spent_ = 0;
};

#endif
