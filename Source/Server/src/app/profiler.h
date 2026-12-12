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
 * The profiler: CPU cycles (rdtsc) spent per task. Code measures a task
 * with start() and stop(task, start's value); task numbers 0..45 are named
 * in profiler.cpp. Every PROF_FREQ seconds (tick(), once a tick) the ten
 * busiest tasks are shown to every character with CF_PROF (#prof), as a
 * share of the time (the speed test at start-up measures the cycles per
 * second), and the table starts again. Cycle counts differ from run to
 * run: never in a golden script.
 *
 * One Profiler belongs to the Game (game().profiler).
 */
#ifndef OPENMERC_PROFILER_H
#define OPENMERC_PROFILER_H

class Profiler {
  public:
    static constexpr int MAX_BEST = 10; /* tasks shown */
    static constexpr int PROF_FREQ = 2; /* seconds between reports */

    /* the speed test: count the cycles in one second (sleeps a second) */
    void measure_speed(void);

    unsigned long long start(void) const;
    /* add the cycles since `cycle` (start()) to task; tasks outside
       0..99 are not counted */
    void stop(int task, unsigned long long cycle);

    /* every tick */
    void tick(void);
    /* start the table again */
    void clear(void);

  private:
    /* the report to the CF_PROF characters */
    void report(void) const;

    unsigned long long table[100] = {};
    double cycles_per_sec = 0; /* 0 until the speed test: shares are inf */
    int ticks = 0;             /* since the last report */
};

#endif
