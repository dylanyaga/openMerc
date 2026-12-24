/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#ifndef OPENMERC_CORE_COMMON_H
#define OPENMERC_CORE_COMMON_H

#define MNAME "openMerc"
#define MHELP "https://github.com/dylanyaga/openMerc/blob/master/HELP.md"
#define MNEWS "https://github.com/dylanyaga/openMerc/blob/master/NEWS.md"
/* the server the client connects to: make SERVER=host[:port] sets these (the
   Makefile passes -DMHOST/-DMPORT); -h/-p override them at start (cmdline.h) */
#ifndef MHOST
#define MHOST "127.0.0.1"
#endif
#ifndef MPORT
#define MPORT 5555
#endif

#include "Common/character_codes.h"
#include "Common/flags.h"
#include "Common/sizes.h"
#include "Common/protocol_codes.h" // the markers of a framed message
#include "Common/tile_flags.h"

struct cmap {
    // common:

    unsigned short x, y; // position

    // for background
    unsigned short ba_sprite; // background image
    unsigned char light;
    unsigned char lamp; // the level the tile's own light makes (no day), 15 = none; see Tile.light
    unsigned int flags;
    unsigned char injured, tomb, death, spell; // the graphics (see Tile in the protocol)
    unsigned short zone;                       // weather zone of the tile (0 = none)

    // for character
    unsigned short ch_sprite; // basic sprite of character
    unsigned char ch_status;  // what the character is doing, animation-wise
    unsigned char ch_stat_off;
    unsigned char ch_speed; // speed of animation
    unsigned short ch_nr;   // character id
    unsigned short ch_id;   // character 'crc'
    unsigned char ch_proz;
    unsigned char ch_alpha; // how opaque it is drawn (0 = fully)
    unsigned int ch_tint;   // 0xRRGGBB its sprite is multiplied by (0 = none)
    unsigned char ch_noshadow;
    unsigned char ch_mark; // what it has for the player (merc_QuestMark), drawn over its head

    // for item
    unsigned short it_sprite;     // basic sprite of item
    unsigned char it_status;      // for items with animation (burning torches etc)
    unsigned char it_alpha;       // how opaque it is drawn (0 = fully)
    unsigned int it_tint;         // 0xRRGGBB its sprite is multiplied by (0 = none)
    unsigned char it_light;       // how strong its light is (0 = it gives none)
    unsigned char ch_light;       // and that of the character
    unsigned int it_light_colour; // 0xRRGGBB, 0 = as a flame
    signed char it_x, it_y;       // how far it is drawn from the tile's own place, pixels right and down

    // for scenery
    unsigned short fg_sprite;     // the foreground: a wall, a tree, a table
    unsigned short decor;         // the decoration over it (0 = none)
    signed char decor_x, decor_y; // how far that is drawn from the tile's own place

    // for local computation -- client only:
    int back; // background
    int obj1; // item
    int obj2; // character

    int obj_xoff, obj_yoff;
    int ovl_xoff, ovl_yoff;

    int idle_ani;
};

struct cplayer {
    // informative stuff
    char name[40];

    int mode; // 0 = slow, 1 = medium, 2 = fast

    // character attributes+abilities
    // [0]=bare value, [1]=modifier, [2]=total value
    int attrib[MAXATTRIB][STAT_PARTS];
    int skill[MAXSKILL][STAT_PARTS];
    int hp[STAT_PARTS];
    int end[STAT_PARTS];
    int mana[STAT_PARTS];

    // temporary attributes
    int a_hp;
    int a_end;
    int a_mana;

    int points;
    int points_tot;
    int kindred;

    // posessions
    int gold;

    // items carried
    int item[MAXINV];
    int item_p[MAXINV];

    // items worn
    int worn[MAXWORN];
    int worn_p[MAXWORN];

    // spells ready
    int spell[MAXSPELL];
    int spell_end[MAXSPELL];      /* the tick (world.ticker) each spell runs out at */
    int spell_duration[MAXSPELL]; /* the length each was cast for, in ticks */
    int spell_perm[MAXSPELL];     /* 1 = it does not run out */

    int armor;
    int weapon;

    int citem, citem_p;
    unsigned citem_money; // the gold on the cursor (0 = none)

    int attack_cn;
    int goto_x, goto_y;
    int misc_action, misc_target1, misc_target2;
    int dir;
};

#define SPR_EMPTY 999 /* the floor of a tile the server has no line of sight to */
/* the marks on a tile, a sprite for each step from 1 (see Tile in the protocol) */
#define SPR_TOMB_RISING 240
#define SPR_DEATH_MIST  280
#define SPR_BLOOD       1079 /* the four marks of a wound, by how hard the blow was */

#endif
