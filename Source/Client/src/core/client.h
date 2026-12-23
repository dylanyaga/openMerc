/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#ifndef OPENMERC_CORE_CLIENT_H
#define OPENMERC_CORE_CLIENT_H

#include "Common/sizes.h"
#include "Common/skill_table.h"
#include "platform/sound.h" /* Sound (app().sound) */

#define VERSION 0x021000

#define MAXSPRITE                                                                                                      \
    (64 *                                                                                                              \
     1024) /* sprite numbers 0..65535: what a tile or an item can hold (the numbers 34768 and up are kept for new sprites) */

/* the classic interface's size (the frame sprite 1 and every position in
   the game's first layout); the canvas is MAXX x MAXY (render.h) */
#define MODEX 800
#define MODEY 600

#define MAPX TILEX
#define MAPY TILEY

#define MS_MOVE    0
#define MS_LB_DOWN 1
#define MS_RB_DOWN 2
#define MS_LB_UP   3
#define MS_RB_UP   4

#define TICK (1000 / TICKS)

#define QSIZE 8

struct xbutton {
    char name[8];
    int skill_nr;
};

struct pdata {
    char cname[80];
    char ref[80];
    char desc[160];

    char changed;

    int hide;
    int show_names;
    int show_proz;
    struct xbutton xbutton[12];
} __attribute__((packed)); // Borland built with byte packing: merc.dat stores this raw

void mouse(int x, int y, int state);

void draw_frame(bool playing);    /* the world and the windows; not playing: before the first tick, and after the end */
void wait_until(unsigned int at); /* the window's events until that time (frame_view.cpp) */
void show_frame(unsigned int at); /* waits for that time, then shows what was drawn (frame_view.cpp) */

void button_command(int nr);

struct key {
    unsigned int usnr;
    unsigned int pass1, pass2;
    char name[40];
    int race;
};

// on-disk sizes of the Borland build (merc.dat); must not change
static_assert(sizeof(struct pdata) == 477, "struct pdata must match the Borland merc.dat layout");
static_assert(sizeof(struct key) == 56, "struct key must match the Borland merc.dat layout");

struct look {
    unsigned char autoflag;
    unsigned short worn[MAXWORN];
    unsigned short sprite;
    unsigned int points;
    char name[40];
    unsigned int hp;
    unsigned int end;
    unsigned int mana;
    unsigned int a_hp;
    unsigned int a_end;
    unsigned int a_mana;
    unsigned short nr;
    unsigned short id;
    unsigned char extended;
    unsigned short item[MAXSHOP];
    unsigned int price[MAXSHOP];
    unsigned int pl_price;
};

#define CITEM_BUILDING 46 /* the hand of a god in build mode "holds" this */

#define HL_BUTTONBOX 1
#define HL_STATBOX   2
#define HL_BACKPACK  3
#define HL_EQUIPMENT 4
#define HL_MAP       8
#define HL_SHOP      9
#define HL_STATBOX2  10

#define CT_NONE 1
#define CT_TAKE 2
#define CT_DROP 3
#define CT_USE  4
#define CT_GIVE 5
#define CT_WALK 6
#define CT_HIT  7
#define CT_SWAP 8
#define CT_SEL  9

#endif
