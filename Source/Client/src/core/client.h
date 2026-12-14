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

#define VERSION 0x020F00

#define MAXSPRITE                                                                                                      \
    (64 *                                                                                                              \
     1024) /* sprite numbers 0..65535: what a tile or an item can hold (the numbers 34768 and up are kept for new sprites) */

/* the classic interface's size (the frame sprite 1 and every position in
   engine.cpp/input.cpp); the canvas is MAXX x MAXY (render.h) */
#define MODEX 800
#define MODEY 600

//#define DB_WINDOWED

#define MAPX TILEX
#define MAPY TILEY

#define MS_MOVE    0
#define MS_LB_DOWN 1
#define MS_RB_DOWN 2
#define MS_LB_UP   3
#define MS_RB_UP   4

#define TICK (1000 / TICKS)

#define HIGH_VAL (1 << 30)

#define QSIZE 8

struct xbutton {
    char name[8];
    int skill_nr;
    //   int skill_strength;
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

void add_look(unsigned short nr, char *name, unsigned short id);
int attrib_needed(int n, int v);
int hp_needed(int v);
int end_needed(int v);
int mana_needed(int v);
int skill_needed(int n, int v);
void xlog(char font, const char *format, ...) __attribute__((format(printf, 2, 3)));
void reset_block(void);

void options(void);

void engine_tick(void);
void eng_display(int init);    /* draw the world and the panels (engine.cpp) */
void eng_flip(unsigned int t); /* wait for time t, show the frame (engine.cpp) */
void init_engine(void);

void button_command(int nr);
void cmd_exit(void);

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

#define HL_BUTTONBOX 1
#define HL_STATBOX   2
#define HL_BACKPACK  3
#define HL_EQUIPMENT 4
#define HL_SPELLBOX  5
#define HL_CITEM     6
#define HL_MONEY     7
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

/* the skill list (engine.cpp): the skill shown at place pos, learned
   first, by sort key and name (client().screen.skill_order) */
void reset_skill_order(void);
void sort_skills(void);
const SkillRow &sorted_skill(int pos);
extern const char *const at_name[];

void tlog(char *text, char font);
void do_msg(void);

#endif
