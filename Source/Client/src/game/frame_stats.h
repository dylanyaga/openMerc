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
