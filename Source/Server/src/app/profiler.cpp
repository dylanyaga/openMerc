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
 * The profiler (profiler.h).
 */
#include <string.h>
#include <unistd.h>

#include "core/server.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/rdtsc.h"

/* the task numbers' names (the caller's argument to stop()); 46..99 have
   none and must not be used */
static const char *const profname[100] = {
        "misc",                 //0
        "  pathfinder",         //1
        "  area_log",           //2
        "  area_say",           //3
        "  area_sound",         //4
        "  area_notify",        //5
        "  npc_shout",          //6
        "  update_char",        //7
        " regenerate",          //8
        "  add_light",          //9
        " getmap",              //10
        " change",              //11
        " act",                 //12
        " pop_tick",            //13
        " effect_tick",         //14
        " item_tick",           //15
        "   can_see",           //16
        "   can_go",            //17
        "   compute_dlight",    //18
        "   remove_lights",     //19
        "   add_lights",        //20
        "   char_can_see",      //21
        "   char_can_see_item", //22
        "   god_create_item",   //23
        " driver",              //24
        "tick",                 //25
        "global_tick",          //26
        " npc_driver",          //27
        "  drv_dropto",         //28
        "  drv_pickup",         //29
        "  drv_give",           //30
        "  drv_use",            //31
        "  drv_bow",            //32
        "  drv_wave",           //33
        "  drv_turn",           //34
        "  drv_attack",         //35
        "  drv_moveto",         //36
        "  drv_skill",          //37
        "  drv_use",            //38
        "  npc_high",           //39
        "  plr_driver_med",     //40
        " (unused)",            //41
        "net IO",               //42
        "IDLE",                 //43
        "compress",             //44
        " plr_save_char",       //45
};

void Profiler::measure_speed(void)
{
    unsigned long long t1, t2;

    t1 = rdtsc();
    sleep(1);
    t2 = rdtsc();
    t1 = t2 - t1;
    cycles_per_sec = ((t1 + 25000000) / 50000000) * 50000000;
    xlog("Speed test: %.0f Mhz", cycles_per_sec / 1000000);
}

void Profiler::report(void) const
{
    int bestn[MAX_BEST];
    unsigned long long bestv[MAX_BEST];
    int m, n;

    for (n = 0; n < MAX_BEST; n++) {
        bestn[n] = -1;
        bestv[n] = 1;
    }

    for (n = 0; n < 100; n++) {
        for (m = 0; m < MAX_BEST; m++) {
            if (table[n] > bestv[m]) {
                if (m < (MAX_BEST - 1)) {
                    memmove(&bestv[m + 1], &bestv[m], sizeof(long long) * ((MAX_BEST - 1) - m));
                    memmove(&bestn[m + 1], &bestn[m], sizeof(int) * ((MAX_BEST - 1) - m));
                }
                bestv[m] = table[n];
                bestn[m] = n;
                break;
            }
        }
    }

    for (Character co : Character::all()) {
        int font;

        if (!co.has(CF_PROF)) {
            continue;
        }

        for (n = 0; n < MAX_BEST && bestn[n] != -1; n++) {
            if (strcmp(profname[bestn[n]], "IDLE") == 0) {
                font = 3;
            } else {
                font = 2;
            }

            co.log(font, "%-20.20s %-3.2f%%\n", profname[bestn[n]],
                   (double)(100.0) / (double)(cycles_per_sec * PROF_FREQ) * (double)(table[bestn[n]]));
        }
        co.log(2, " \n");
    }
}

void Profiler::tick(void)
{
    ticks++;
    if (ticks < TICKS * PROF_FREQ) {
        return;
    }
    ticks = 0;

    report();
    clear();
}

void Profiler::clear(void)
{
    int n;

    for (n = 0; n < 100; n++) {
        table[n] = 0;
    }
}

unsigned long long Profiler::start(void) const
{
    return rdtsc();
}

void Profiler::stop(int task, unsigned long long cycle)
{
    unsigned long long td;

    td = rdtsc() - cycle;

    if (task >= 0 && task < 100) {
        table[task] += td;
    }
}
