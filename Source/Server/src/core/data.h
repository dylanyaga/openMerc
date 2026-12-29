/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#ifndef OPENMERC_DATA_H
#define OPENMERC_DATA_H

#include <stdint.h>
#include "Common/flags.h"
#include "Common/skill_table.h"

// Layout note: the structs below are laid out as the compiler does it (fields
// naturally aligned, nothing packed). They live in memory and world.db: the
// database's field tables (record_fields.cpp) give each field's place with
// offsetof, so no file keeps their layout. Use fixed-width types, never long
// or time_t, in these structs, so a field means the same on every build.

// For all .used:
#define USE_EMPTY     ((unsigned char)0)
#define USE_ACTIVE    ((unsigned char)1)
#define USE_NONACTIVE ((unsigned char)2)

/*********/
/* Globs */
/*********/

/* CS, 991113: SIZEs in one header */
#define GLOBSIZE (sizeof(struct global))

#define GF_LOOTING    (1 << 0)
#define GF_MAYHEM     (1 << 1)
#define GF_CLOSEENEMY (1 << 2)
#define GF_CAP        (1 << 3)
#define GF_SPEEDY     (1 << 4)
#define GF_DIRTY      (1 << 5)

struct global {
    int mdtime;
    int mdday;
    int mdyear;
    int dlight;

    int character_cnt;
    int item_cnt;
    int effect_cnt;

    int reset_char;
    int reset_item;

    int ticker;

    long long total_online_time;

    int flags;

    long long uptime;

    int awake;

    int players_online;
    int queuesize;

    long long recv;
    long long send;

    int load_avg;

    int32_t load;

    int max_online;

    char fullmoon;
    char newmoon;

    unsigned long long unique;

    int cap;
};

/*******/
/* Map */
/*******/

// 32 bits for flag (static)
/* MF_*: Common/flags.h */

/* CS, 991204: NOFIGHT */

// plus 32 bits for dynamic flags
#define MF_GFX_INJURED  (1ULL << 32)
#define MF_GFX_INJURED1 (1ULL << 33)
#define MF_GFX_INJURED2 (1ULL << 34)

#define MF_GFX_TOMB   ((1ULL << 35) | (1ULL << 36) | (1ULL << 37) | (1ULL << 38) | (1ULL << 39))
#define MF_GFX_TOMB1  (1ULL << 35)
#define MF_GFX_DEATH  ((1ULL << 40) | (1ULL << 41) | (1ULL << 42) | (1ULL << 43) | (1ULL << 44))
#define MF_GFX_DEATH1 (1ULL << 40)

/* (bits 45 to 53 are free) */

/* the spell visual on the tile (Common/spell_visuals.h), 0..255 */
#define MF_GFX_SPELL  (255ULL << 54) /* bits 54..61 */
#define MF_GFX_SPELL1 (1ULL << 54)

/* CS, 991113: SIZEs in one header */
#define MAPSIZE (sizeof(struct map) * MAPX * MAPY)

struct map {
    unsigned short sprite;  // background image
    unsigned short fsprite; // foreground sprite

    // for fast access to objects & characters
    unsigned int ch, to_ch;
    unsigned int it;

    unsigned short dlight; // percentage of dlight
    short light;           // strength of light (objects only, daylight is computed independendly)

    unsigned short zone; // weather zone (0 = none; the zone table is in content/), painted in the map's content files

    unsigned short decor;         // the decoration's sprite: scenery drawn over the foreground (0 = none)
    signed char decor_x, decor_y; // how far it is moved from the tile's own place, pixels right and down
    signed char item_x, item_y;   // the same for whatever item is on the tile (on a table: up)
    unsigned int pad;             // always 0: tiles are compared byte by byte, so no byte may be the compiler's own

    unsigned long long flags; // s.a.
};
static_assert(sizeof(struct map) == 40, "a tile is 40 bytes");

/**************/
/* Characters */
/**************/

/* KIN_*, CF_*: Common/flags.h */

#define SK_HAND     0
#define SK_KARATE   1
#define SK_SWORD    3
#define SK_AXE      4
#define SK_DAGGER   2
#define SK_STAFF    5
#define SK_TWOHAND  6 // two handed weapon
#define SK_LOCK     7
#define SK_STEALTH  8
#define SK_PERCEPT  9
#define SK_SWIM     10
#define SK_MSHIELD  11
#define SK_BARTER   12
#define SK_REPAIR   13
#define SK_LIGHT    14
#define SK_RECALL   15
#define SK_WIMPY    16
#define SK_PROTECT  17
#define SK_ENHANCE  18
#define SK_STUN     19
#define SK_CURSE    20
#define SK_BLESS    21
#define SK_IDENT    22
#define SK_RESIST   23
#define SK_BLAST    24
#define SK_DISPEL   25
#define SK_HEAL     26
#define SK_GHOST    27
#define SK_REGEN    28
#define SK_REST     29
#define SK_MEDIT    30
#define SK_SENSE    31
#define SK_IMMUN    32
#define SK_SURROUND 33
#define SK_CONCEN   34
#define SK_WARCRY   35
/* the two spell items a warcry puts on each one it frightens (their temp): the
   stun (its own number, so the two don't replace each other) and the fear
   (-15 to every attribute; the skill's own number, as stored in the world) */
#define SK_WARCRY_STUN (SK_WARCRY + 100)
#define SK_WARCRY_FEAR SK_WARCRY
/* the spell item an item gives (spell_from_item) when it names no spell of its own: one at a time */
#define SK_ITEMSPELL 101

/* the values of an NPC's special driver and sub-driver */
#include "core/npc_special.h"
#include "core/char_slots.h"
#include "core/char_layout.h"
#include "Common/itemdrivers.h"
#include "core/effects.h"

/* level differences permitted for attack / group */
#define ATTACK_RANGE 3
#define GROUP_RANGE  3
#define TALK_RANGE   5 /* tiles: how near a player must be to an NPC to trade with it or talk about quests */

/* CS, 991113: SIZEs in one header */
#define CHARSIZE  (sizeof(struct character) * MAXCHARS)
#define TCHARSIZE (sizeof(struct character) * MAXTCHARS)

/* a character's sounds: its sound set starts at struct character's
   sound, each one is that plus one of these (Character::sound_of) */
enum CharSound {
    SND_CAST = 1,          /* casting a spell */
    SND_DEATH = 2,         /* the death cry */
    SND_HIT_NO_DAMAGE = 3, /* a hit that did no damage */
    SND_HIT = 4,           /* a hit that did damage */
    SND_MISS = 5,          /* a miss */
    SND_BLAST = 6,         /* Blast hitting its target */
    SND_HOSTILE_SPELL = 7, /* Curse or Stun taking hold */
};

/* the parts of an item's stat bonus (attrib[AT_][], skill[SK_][], hp[], end[],
   mana[]; see struct item) */
enum ItemBonus {
    IB_WORN = 0,     /* while worn (or, for a permanent spell, added to the powers) */
    IB_ACTIVE = 1,   /* while active */
    IB_REQUIRED = 2, /* not a bonus: the minimum needed to wear or use it */
};

struct character {
    unsigned char used; // 1
    // general

    char name[40];             // 41
    char reference[40];        // 81
    char description[LENDESC]; // 281

    int kindred; // 285

    int connection;            // 289: the number of the connection that plays it
    unsigned int pass1, pass2; // 297

    unsigned short sprite; // 299, sprite base value, 1024 dist
    unsigned short sound;  // 301, sound base value, 64 dist

    unsigned long long flags; // 309

    short int alignment; // 311

    unsigned short temple_x; // 313, position of temple for recall and dying
    unsigned short temple_y; // 315

    unsigned short tavern_x; // 317, position of last temple for re-login
    unsigned short tavern_y; // 319

    unsigned short temp; // 321, created from template n

    // character stats: attrib[AT_][], skill[SK_][], hp[], end[], mana[] by StatPart (Common/sizes.h)

    unsigned char attrib[MAXATTRIB][STAT_PARTS];

    unsigned short hp[STAT_PARTS];
    unsigned short end[STAT_PARTS];
    unsigned short mana[STAT_PARTS];

    unsigned char skill[MAXSKILL][STAT_PARTS];

    unsigned char weapon_bonus;
    unsigned char armor_bonus;

    // temporary attributes
    int a_hp;
    int a_end;
    int a_mana;

    unsigned char light; // strength of lightsource
    unsigned char mode;  // 0 = slow, 1 = medium, 2 = fast
    short int speed;

    int points;
    int points_tot;

    // summary of weapons + armor
    short int armor;
    short int weapon;

    // map stuff
    short int x, y;     // current position x,y NOTE: x=-1, y=-1 = void
    short int tox, toy; // target coordinated, where the char will be next turn
    short int frx, fry; // where the char was last turn
    short int status;   // what the character is doing, animation-wise
    short int status2;  // for plr_misc(): what is misc?
    unsigned char dir;  // direction character is facing

    // posessions
    int gold;

    // items carried
    unsigned int item[MAXINV];

    // items worn
    unsigned int worn[MAXWORN];

    // spells active on character
    unsigned int spell[MAXSPELL];

    // item currently in hand (mouse cursor)
    unsigned int citem;

    int64_t creation_date;
    int64_t login_date;

    unsigned int addr;

    // misc
    unsigned int current_online_time;
    unsigned int total_online_time;
    unsigned int comp_volume;
    unsigned int raw_volume;
    unsigned int idle;

    // generic driver data
    unsigned short attack_cn;     // target for attacks, will attack if set (prio 4)
    unsigned short skill_nr;      // skill to use/spell to cast, will cast if set (prio 2)
    unsigned short skill_target1; // target for skills/spells
    unsigned short skill_target2; // target for skills/spells
    unsigned char walking;        // will walk to goto_x,goto_y if set (prio 3): walk_to(), stop_walking()
    unsigned short goto_x;        // any tile, (0, 0) too; means nothing while walking is 0
    unsigned short goto_y;
    unsigned short use_nr; // will use worn item nr if set (prio 1)

    unsigned short misc_action;  // drop, pickup, use, whatever (prio 5)
    unsigned short misc_target1; // item for misc_action
    unsigned short misc_target2; // location for misc_action

    unsigned short cerrno; // error/success indicator for last action (act.cpp level)

    unsigned short escape_timer;  // can try again to escape in X ticks
    unsigned short enemy[4];      // currently being fought against by these
    unsigned short current_enemy; // currently fighting against X

    unsigned short retry; // retry current action X times

    unsigned short stunned; // is stunned for X ticks

    // misc stuff added later:
    char speed_mod;   // race dependand speed modification
    char last_action; // last action was success/failure (driver_generic level)
    char depot_sold;  // items from depot where sold to pay for the rent

    char gethit_dam;   // damage for attacker when hitting this char
    char gethit_bonus; // race specific bonus for above

    unsigned char light_bonus; // char emits light all the time

    char passwd_hash[128]; // crypt() of the password (game/session/passwords.h); counts while CF_PASSWD is set

    char lastattack;     // neater display: remembers the last attack animation
    unsigned char alpha; // how opaque the character is drawn, 1..255; 0 = not set (opaque)

    unsigned short sprite_override;

    unsigned int depot[MAXDEPOT];

    int depot_cost;

    int luck;

    int unreach, unreachx, unreachy;

    int monster_class; // monster class (was "class", a C++ keyword)

    unsigned int tint; // 0xRRGGBB the character's sprite is multiplied by; 0 = none

    int64_t logout_date;

    unsigned int own; // a placed NPC's template: the bits of the values that are its own, not its kind's
                      // (Common/placed_npc.h)

    // what a character holds by who owns it (core/char_layout.h)
    char_layout::Any any;
    char_layout::Player player;
    char_layout::Corpse corpse;
    char_layout::Npc npc;
    char_layout::NpcState npc_state;
};

/*********/
/* Items */
/*********/

/* IF_*: Common/flags.h */
#define IF_WEAPON   (IF_WP_SWORD | IF_WP_DAGGER | IF_WP_AXE | IF_WP_STAFF | IF_WP_TWOHAND)
#define IF_SELLABLE (IF_WEAPON | IF_MISC | IF_MAGIC | IF_ARMOR)

#define ITEMSIZE  (sizeof(struct item) * MAXITEM)
#define TITEMSIZE (sizeof(struct item) * MAXTITEM)

struct item {
    unsigned char used;    // 1
    char name[40];         // 41
    char reference[40];    // 81, a pair of boots
    char description[200]; // 281, A pair of studded leather boots.

    unsigned long long flags; // 289, s.a.

    unsigned int value;       // 293, value to a merchant
    unsigned short placement; // 295, see constants above

    unsigned short temp; // 297, created from template temp

    unsigned char damage_state; // 298, has reached damage level X of 5, 0=OK, 4=almost destroyed, 5=destroyed

    // states for non-active [0] and active[1]
    unsigned int max_age[2];     // 306, maximum age per state
    unsigned int current_age[2]; // 314, current age in current state

    unsigned int max_damage;     // 318, maximum damage per state
    unsigned int current_damage; // 322, current damage in current state

    // modifiers - modifiers apply only when the item is being
    // worn (wearable objects) or when spell is cast. After duration expires,
    // the effects are removed.

    // modifiers by ItemBonus - modifier [IB_WORN] applies when the item is being
    // worn (wearable objects) or is added to the powers (spells) for permanent spells
    // modifier [IB_ACTIVE] applies when it is active
    // modifier [IB_REQUIRED] is not a modifier but the minimum value that attibute/skill must have to wear or use
    // the item

    char attrib[MAXATTRIB][3]; // 337

    short hp[3];   // 343
    short end[3];  // 349
    short mana[3]; // 355

    char skill[MAXSKILL][3]; // 505

    char armor[2];  // 506
    char weapon[2]; // 507

    short light[2]; // 511

    unsigned int duration; // 515
    unsigned int cost;     // 519
    unsigned int power;    // 523
    unsigned int active;   // 527

    // map stuff
    unsigned short int x, y;        // 531, current position        NOTE: x=0, y=0 = void
    unsigned short carried;         // 533, carried by character carried
    unsigned short sprite_override; // 535, used for potions/spells which change the character sprite

    unsigned short sprite[2]; // 543, not in use, and in use; for a spell or what casts one the second is its icon
    unsigned char status[2];  // 545

    char gethit_dam[2]; // 547, damage for hitting this item

    char min_rank;             // minimum rank to wear the item
    unsigned char alpha;       // how opaque the item is drawn, 1..255; 0 = not set (opaque)
    unsigned int tint;         // 0xRRGGBB the item's sprite is multiplied by; 0 = none
    unsigned int light_colour; // 0xRRGGBB the colour of its light; 0 = as a flame

    unsigned int
            own; // a placed item: the bits of the values that are its own, not its template's (Common/placed_item.h)

    unsigned char driver;  // 596, special routines for LOOKSPECIAL and USESPECIAL
    unsigned int data[10]; // 634, driver data
};

/***********/
/* Effects */
/***********/

#define EF_MOVEBLOCK  1
#define EF_SIGHTBLOCK 2

/* CS, 991113: SIZEs in one header */
#define EFFECTSIZE (sizeof(struct effect) * MAXEFFECT)

struct effect {
    unsigned char used;
    unsigned char flags;

    unsigned char type; // what type of effect (FX_)

    unsigned int duration; // time effect will stay

    unsigned int data[10]; // some data
};

static_assert(MAXWORN == MAXSPELL, "some loops walk worn[] and spell[] together with one bound");

#endif
