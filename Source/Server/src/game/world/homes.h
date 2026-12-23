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
 * Where characters belong: the temples they come alive at and are recalled to.
 */
#ifndef OPENMERC_HOMES_H
#define OPENMERC_HOMES_H

struct Place {
    int x, y;
};

inline constexpr Place TEMPLE_OF_SKUA{512, 512}, TEMPLE_OF_THE_PURPLE_ONE{558, 542}, STAFF_ROOM{813, 165};

#endif
