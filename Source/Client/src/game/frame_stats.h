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
 * The frame loop's counts (engine.cpp engine()): frames drawn and skipped,
 * time idle, the percentages shown by the debug keys (main.cpp).
 */
#ifndef OPENMERC_CLIENT_FRAME_STATS_H
#define OPENMERC_CLIENT_FRAME_STATS_H

struct FrameStats {
    int frame = 0;            /* frames since the percentages were last worked out */
    int idle = 0;             /* time slept in that span */
    int ttime = 0, xtime = 0; /* time in that span */
    int pskip = 0, pidle = 0; /* frames skipped, time idle: percent */
    int tput = 0;
};

#endif
