/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sun and the moon by the game's clock: how bright the day is (what the server lights the world with) and where the
   light comes from (what the client's shadows go by). x of the map grows to the south, y to the east. */
#ifndef OPENMERC_COMMON_DAYLIGHT_H
#define OPENMERC_COMMON_DAYLIGHT_H

#include <cmath>

constexpr int SKY_HOUR = 3600;         /* ticks in a game hour */
constexpr int SKY_DAY = 24 * SKY_HOUR; /* and in a day */

/* how bright the day is, 0..255, so many ticks after midnight: it dawns from six to seven and gets dark from ten to
   eleven */
inline int day_light(int time)
{
    if (time < SKY_HOUR * 6 || time >= SKY_HOUR * 23) {
        return 0;
    }
    if (time < SKY_HOUR * 7) {
        return (time - SKY_HOUR * 6) * 255 / SKY_HOUR;
    }
    return time < SKY_HOUR * 22 ? 255 : (SKY_HOUR * 23 - time) * 255 / SKY_HOUR;
}

/* how bright the moon is, 0..14, on a day of the year: new on the first of a month of 28, full in the middle of it */
inline int moon_light(int day)
{
    const int of_month = day % 28 + 1;

    return of_month == 1 ? 0 : of_month > 14 ? 28 - of_month : of_month;
}

struct SkyLight {
    float x, y;     /* the direction to it on the map, length 1 */
    float slope;    /* how steep it stands: a thing's height / the length of its shadow */
    float strength; /* 0..255 */
    bool moon;

    bool operator==(const SkyLight &) const = default;
};

/* hour 0..24; moon 0..14, how full it is */
inline SkyLight sky_light(float hour, int moon)
{
    const float day = (float)day_light((int)(hour * (float)SKY_HOUR));
    const bool night = day <= (float)moon;
    /* it rises in the east, stands in the south at the middle of its way and sets in the west; the moon is up before the
       last of the day is gone, and until after the first of the next */
    const float way = (night ? (hour < 12 ? hour + 2 : hour - 22) / 9.0f : (hour - 6) / 17.0f) * 3.14159265f;
    const float high = (14.0f + 44.0f * std::sin(way)) * 3.14159265f / 180.0f;

    return {std::sin(way), std::cos(way), std::tan(high), night ? (float)moon : day, night};
}

#endif
