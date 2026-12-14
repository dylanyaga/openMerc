/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <zlib.h>
#include "Common/protocol_codes.h" // the markers of a framed message
#include "Common/sizes.h"          // TILEX, TILEY: the window of tiles a client is shown

#define INJURED  (1u << 0)
#define INJURED1 (1u << 1)
#define INJURED2 (1u << 2)
#define STONED   (1u << 3)
#define INFRARED (1u << 4)
#define UWATER   (1u << 5)
#define ROOFED   (1u << 6) /* the tile is indoors: weather does not reach it */

#define ISUSABLE (1u << 7)
#define ISITEM   (1u << 8)
#define ISCHAR   (1u << 9)
#define INVIS    (1 << 10)
#define STUNNED  (1 << 11)
#define TOMB     ((1u << 12) | (1u << 13) | (1u << 14) | (1u << 15) | (1u << 16))
#define TOMB1    (1u << 12)
#define DEATH    ((1u << 17) | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 21))
#define DEATH1   (1u << 17)
#define EMAGIC   ((1U << 22) | (1U << 23) | (1U << 24))
#define EMAGIC1  (1U << 22)
#define GMAGIC   ((1U << 25) | (1U << 26) | (1U << 27))
#define GMAGIC1  (1U << 25)
#define CMAGIC   ((1U << 28) | (1U << 29) | (1U << 30))
#define CMAGIC1  (1U<<28
#define WARM (1u << 31) /* the item here gives light: snow does not settle on it */

struct cmap {
    // for background
    short int ba_sprite; // background image
    unsigned char light;
    unsigned char lamp; // the level the tile's own light makes (no day), 15 = none; see Tile.light
    unsigned int flags;
    unsigned int flags2;
    unsigned short zone; // weather zone of the tile (0 = none)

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

    // for item
    short int it_sprite;     // basic sprite of item
    unsigned char it_status; // for items with animation (burning torches etc)
    unsigned char it_alpha;  // how opaque the item is drawn (0 = opaque)
    unsigned int it_tint;    // 0xRRGGBB the item is multiplied by (0 = none)
} __attribute__((packed));

struct cplayer {
    // informative stuff
    char name[40];

    int mode; // 0 = slow, 1 = medium, 2 = fast

    // character stats
    // [0]=bare value, 0=unknown
    // [1]=preset modifier, is race/npc dependend
    // [2]=race specific maximum
    // [3]=race specific difficulty to raise (0=not raisable, 1=easy ... 10=hard)
    // [4]=dynamic modifier, depends on equipment and spells
    // [5]=total value

    unsigned char attrib[MAXATTRIB][6];

    unsigned short hp[6];
    unsigned short end[6];
    unsigned short mana[6];

    unsigned char skill[100][6]; // room for 100 on the wire; MAXSKILL (50) are sent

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

    int spell[MAXSPELL];
    char active[MAXSPELL];

    int weapon;
    int armor;

    int citem, citem_p;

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
#define LO_NONACTIVE 5
#define LO_PASSWORD  6
#define LO_SLOW      7
#define LO_FAILURE   8
#define LO_SHUTDOWN  9
#define LO_TAVERN    10
#define LO_VERSION   11
#define LO_EXIT      12
#define LO_USURP     13
#define LO_KICKED    14

#define SPR_INVISIBLE   0
#define SPR_GENERIC_INT 1
#define SPR_FONT        2
#define SPR_INV_INT     3
#define SPR_BLOCK_INV   4
#define SPR_MAGIC_INT   5
#define SPR_LOOK_INT    6

#define SPR_RANK0  10
#define SPR_RANK1  11
#define SPR_RANK2  12
#define SPR_RANK3  13
#define SPR_RANK4  14
#define SPR_RANK5  15
#define SPR_RANK6  16
#define SPR_RANK7  17
#define SPR_RANK8  18
#define SPR_RANK9  19
#define SPR_RANK10 20
#define SPR_RANK11 21
#define SPR_RANK12 22
#define SPR_RANK13 23
#define SPR_RANK14 24
#define SPR_RANK15 25
#define SPR_RANK16 26
#define SPR_RANK17 27
#define SPR_RANK18 28
#define SPR_RANK19 29
#define SPR_RANK20 30

#define SPR_COIN5 36
#define SPR_COIN2 37
#define SPR_COIN1 38
#define SPR_COIN3 39
#define SPR_COIN4 40

#define SPR_FONT_SMALL 701

#define SPR_EMPTY 999

#define SPR_TUNDRA_GROUND 1001
#define SPR_DESERT_GROUND 1002
#define SPR_HELMET        1003
#define SPR_BODY_ARMOR    1004
#define SPR_LEG_ARMOR     1005
#define SPR_SWORD         1006
#define SPR_DAGGER        1007
#define SPR_GROUND1       1008
#define SPR_KEY           1009
#define SPR_STONE_GROUND1 1010
#define SPR_TORCH1        1011
#define SPR_LIZARD_POOL   1012
#define SPR_WOOD_GROUND   1013
#define SPR_CLOAK         1014
#define SPR_BELT          1015
#define SPR_AMULET        1016
#define SPR_BOOTS         1017
#define SPR_ARM_ARMOR     1018
#define SPR_TEMPLAR_POOL  1019

#define SPR_TORCH2 1026

#define SPR_TAVERN_GROUND   1034
#define SPR_GOLD_CLOAK      1035
#define SPR_ARM_GOLD_ARMOR  1036
#define SPR_STEEL_BOOTS     1037
#define SPR_GOLD_BOOTS      1038
#define SPR_LEG_GOLD_ARMOR  1039
#define SPR_BODY_GOLD_ARMOR 1040
#define SPR_GOLD_HELMET     1041
#define SPR_STEEL_CLOAK     1042
#define SPR_GOLD_SWORD      1043
#define SPR_LIGHT_GREEN     1044

#define SPR_STONE_GROUND2      1052
#define SPR_LEATHER_LEGGINGS   1053
#define SPR_LEATHER_SLEEVES    1054
#define SPR_BODY_LEATHER_ARMOR 1055
#define SPR_LEATHER_HELMET     1056
#define SPR_LEATHER_CLOAK      1057
#define SPR_CLUB               1058

#define SPR_LIGHT_GREEN2 1060
#define SPR_LIGHT_GREEN3 1068

#define SPR_WALL            1200
#define SPR_MOUNTAIN_WALL   1202
#define SPR_HIGH_MOUNTAIN   1204
#define SPR_MEDIUM_MOUNTAIN 1206
#define SPR_LOW_MOUNTAIN    1208
#define SPR_STONE_WALL      1210

#define SPR_TEMPLAR   2000
#define SPR_LIZARD    (SPR_TEMPLAR + 1024)
#define SPR_HARAKIM   (SPR_LIZARD + 1024)
#define SPR_MERCENARY (SPR_HARAKIM + 1024)

/* struct player is now Connection (connection.h) */
