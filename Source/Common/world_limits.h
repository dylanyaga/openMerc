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
 * How big the world is and how much it holds: the server's arrays, and what the content (world.db, content/) may name.
 * Shared by the server and Studio. The client has a map of its own, the window it is shown (sizes.h).
 */
#ifndef OPENMERC_COMMON_WORLD_LIMITS_H
#define OPENMERC_COMMON_WORLD_LIMITS_H

inline constexpr int MAPX = 1024; /* tiles */
inline constexpr int MAPY = 1024;

/* record 0 of each is never used */
inline constexpr int MAXCHARS = 8192;
inline constexpr int MAXITEM = 96 * 1024;
inline constexpr int MAXTCHARS = 4548; /* character templates */
inline constexpr int MAXTITEM = 4548;  /* item templates */

inline constexpr int LIGHTDIST = 10; /* tiles a light reaches */

#endif
