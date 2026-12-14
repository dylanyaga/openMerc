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
 * The game's calendar: the length of its hour, day and year in ticks and days,
 * and the four seasons a year is made of (user's choice: from the game's own
 * date, not the real one; a game year of 300 days is about 17 real days, so a
 * season lasts about 4 real days).
 */
#ifndef OPENMERC_CALENDAR_H
#define OPENMERC_CALENDAR_H

inline constexpr int MD_HOUR = 3600; /* ticks in a game hour */
inline constexpr int MD_DAY = MD_HOUR * 24;
inline constexpr int MD_YEAR = 300; /* days in a game year */

enum class Season {
    spring,
    summer,
    autumn,
    winter
};
inline constexpr int SEASONS = 4;

/* the season of a day of the year (globals()->mdday, 0 .. MD_YEAR - 1); a day outside the year counts as the
   nearest end of it */
inline constexpr Season season_of(int mdday)
{
    const int day = mdday < 0 ? 0 : mdday >= MD_YEAR ? MD_YEAR - 1 : mdday;

    return static_cast<Season>(day * SEASONS / MD_YEAR);
}

inline constexpr const char *season_name(Season s)
{
    return s == Season::spring ? "spring" : s == Season::summer ? "summer" : s == Season::autumn ? "autumn" : "winter";
}

#endif
