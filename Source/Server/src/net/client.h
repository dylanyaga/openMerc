/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#ifndef OPENMERC_CLIENT_H
#define OPENMERC_CLIENT_H

#include <zlib.h>
#include "Common/protocol_codes.h" // the markers of a framed message
#include "Common/sizes.h"          // TILEX, TILEY: the window of tiles a client is shown
#include "Common/tile_flags.h"

struct cmap {
    // for background
    short int ba_sprite; // background image
    unsigned char light;
    unsigned char lamp; // the level the tile's own light makes (no day), 15 = none; see TileLights
    unsigned int flags;
    unsigned char injured, tomb, death, spell; // the graphics (see Tile in the protocol)
    unsigned short zone;                       // weather zone of the tile (0 = none)

    // for character
    short int ch_sprite; // basic sprite of character
    unsigned char ch_status2;
    unsigned char ch_status; // what the character is doing, animation-wise
    unsigned char ch_speed;  // speed of animation
    unsigned short ch_nr;
    unsigned short ch_id;
    unsigned char ch_proz;  // health in percent
    unsigned char ch_alpha; // how opaque the character is drawn (0 = opaque)
    unsigned int ch_tint;   // 0xRRGGBB the character is multiplied by (0 = none)
    unsigned char ch_noshadow;
    unsigned char ch_light; // how strong the light is it gives (0 = none)
    unsigned char ch_mark;  // what it has for the viewer (merc_QuestMark), shown over its head

    // for item
    short int it_sprite;          // basic sprite of item
    unsigned char it_status;      // for items with animation (burning torches etc)
    unsigned char it_alpha;       // how opaque the item is drawn (0 = opaque)
    unsigned int it_tint;         // 0xRRGGBB the item is multiplied by (0 = none)
    unsigned char it_light;       // how strong its light is (0 = none)
    unsigned int it_light_colour; // and its colour, 0xRRGGBB (0 = as a flame)
    signed char it_x, it_y;       // how far it is moved from the tile's own place, pixels right and down

    // for scenery
    unsigned short fg_sprite;     // the foreground: a wall, a tree, a table
    unsigned short decor;         // the decoration over it
    signed char decor_x, decor_y; // how far that is moved
} __attribute__((packed));

struct cplayer {
    // informative stuff
    char name[40];

    int mode; // 0 = slow, 1 = medium, 2 = fast

    // character stats, by StatPart (Common/sizes.h)
    unsigned char attrib[MAXATTRIB][STAT_PARTS];

    unsigned short hp[STAT_PARTS];
    unsigned short end[STAT_PARTS];
    unsigned short mana[STAT_PARTS];

    unsigned char skill[MAXSKILL][STAT_PARTS];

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

    // items worn
    int worn[MAXWORN];

    int spell[MAXSPELL];
    int spell_end[MAXSPELL];               /* the tick each spell ends at (-1 = never), as the client was told */
    unsigned int spell_duration[MAXSPELL]; /* the length each was cast for, as the client was told */

    int weapon;
    int armor;

    int citem;

    int attack_cn;
    int goto_x, goto_y;
    int misc_action, misc_target1, misc_target2;
    int dir;

    // server only:
    int x, y;
};

#define LO_CHALLENGE 1
#define LO_IDLE      2
#define LO_NOROOM    3
#define LO_PARAMS    4
#define LO_PASSWORD  6
#define LO_FAILURE   8
#define LO_SHUTDOWN  9
#define LO_TAVERN    10
#define LO_VERSION   11
#define LO_EXIT      12
#define LO_USURP     13
#define LO_KICKED    14

#define SPR_EMPTY 999

#define SPR_GROUND1 1008

#define SPR_TEMPLAR 2000
#define SPR_LIZARD  (SPR_TEMPLAR + 1024)
#define SPR_HARAKIM (SPR_LIZARD + 1024)

#endif
