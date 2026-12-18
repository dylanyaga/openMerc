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
#define X(name, bit, meaning) constexpr unsigned long long MF_##name = 1ull << (bit);
MAP_FLAG_LIST(X)
#undef X

/* CS, 991204: NOFIGHT */

// plus 32 bits for dynamic flags
#define MF_GFX_INJURED  (1ULL << 32)
#define MF_GFX_INJURED1 (1ULL << 33)
#define MF_GFX_INJURED2 (1ULL << 34)

#define MF_GFX_TOMB   ((1ULL << 35) | (1ULL << 36) | (1ULL << 37) | (1ULL << 38) | (1ULL << 39))
#define MF_GFX_TOMB1  (1ULL << 35)
#define MF_GFX_DEATH  ((1ULL << 40) | (1ULL << 41) | (1ULL << 42) | (1ULL << 43) | (1ULL << 44))
#define MF_GFX_DEATH1 (1ULL << 40)

#define MF_GFX_EMAGIC  ((1ULL << 45) | (1ULL << 46) | (1ULL << 47))
#define MF_GFX_EMAGIC1 (1ULL << 45)
#define MF_GFX_GMAGIC  ((1ULL << 48) | (1ULL << 49) | (1ULL << 50))
#define MF_GFX_GMAGIC1 (1ULL << 48)
#define MF_GFX_CMAGIC  ((1ULL << 51) | (1ULL << 52) | (1ULL << 53))
#define MF_GFX_CMAGIC1 (1ULL << 51)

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
    unsigned short pad;  // fills the record to 32 bytes (the flags are 8-aligned)

    unsigned long long flags; // s.a.
};
static_assert(sizeof(struct map) == 32, "a tile is 32 bytes");

/* CS, 991113: Support for new pathfinder */
extern unsigned int mapmark[MAPX][MAPY];
extern unsigned int mapmarker;

/**************/
/* Characters */
/**************/

#define KIN_MERCENARY   (1u << 0)
#define KIN_SEYAN_DU    (1u << 1)
#define KIN_PURPLE      (1u << 2)
#define KIN_MONSTER     (1u << 3)
#define KIN_TEMPLAR     (1u << 4)
#define KIN_ARCHTEMPLAR (1u << 5)
#define KIN_HARAKIM     (1u << 6)
#define KIN_MALE        (1u << 7)
#define KIN_FEMALE      (1u << 8)
#define KIN_ARCHHARAKIM (1u << 9)
#define KIN_WARRIOR     (1u << 10) // arch-merc, warrior
#define KIN_SORCERER    (1u << 11) // arch-merc, sorcerer

#define X(name, bit, meaning) constexpr unsigned long long CF_##name = 1ull << (bit);
CHAR_FLAG_LIST(X)
#undef X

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

/* ch.data[] slot names: chardata.h */
#include "core/chardata.h"
#include "core/char_slots.h"
#include "core/itemdrivers.h"
#include "core/effects.h"

#define RANKS 24

/* level differences permitted for attack / group */
#define ATTACK_RANGE 3
#define GROUP_RANGE  3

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

    int player;                // 289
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

    int32_t creation_date;
    int32_t login_date;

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
    unsigned short goto_x;        // will goto x,y if set (prio 3)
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

    char passwd[16];

    char lastattack;     // neater display: remembers the last attack animation
    unsigned char alpha; // how opaque the character is drawn, 1..255; 0 = not set (opaque)

    short int sprite_override;

    unsigned int depot[MAXDEPOT];

    int depot_cost;

    int luck;

    int unreach, unreachx, unreachy;

    int monster_class; // monster class (was "class", a C++ keyword)

    unsigned int tint; // 0xRRGGBB the character's sprite is multiplied by; 0 = none

    int32_t logout_date;

    // driver data
    int data[MAXCHDATA];
    char text[MAXCHTEXT][160];

    // the slots of data[] by name (core/char_slots.h)
#define CHAR_SLOT_ACCESSOR(name, slot)                                                                                 \
    int &name()                                                                                                        \
    {                                                                                                                  \
        return data[slot];                                                                                             \
    }                                                                                                                  \
    const int &name() const                                                                                            \
    {                                                                                                                  \
        return data[slot];                                                                                             \
    }
    CHAR_SLOTS(CHAR_SLOT_ACCESSOR)
#undef CHAR_SLOT_ACCESSOR
#define CHAR_SLOT_ARRAY_ACCESSOR(name, first, count)                                                                   \
    int &name(int i)                                                                                                   \
    {                                                                                                                  \
        return data[first + i];                                                                                        \
    }                                                                                                                  \
    const int &name(int i) const                                                                                       \
    {                                                                                                                  \
        return data[first + i];                                                                                        \
    }
    CHAR_SLOT_ARRAYS(CHAR_SLOT_ARRAY_ACCESSOR)
#undef CHAR_SLOT_ARRAY_ACCESSOR
#define CHAR_TEXT_ACCESSOR(name, slot)                                                                                 \
    char (&name())[160]                                                                                                \
    {                                                                                                                  \
        return text[slot];                                                                                             \
    }                                                                                                                  \
    const char (&name() const)[160]                                                                                    \
    {                                                                                                                  \
        return text[slot];                                                                                             \
    }
    CHAR_TEXTS(CHAR_TEXT_ACCESSOR)
#undef CHAR_TEXT_ACCESSOR
};

/*********/
/* Items */
/*********/

#define X(name, bit, meaning) constexpr unsigned long long IF_##name = 1ull << (bit);
ITEM_FLAG_LIST(X)
#undef X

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

    unsigned short sprite[2]; // 543, up to 65535 (the client holds 65536 sprites)
    unsigned char status[2];  // 545

    char gethit_dam[2]; // 547, damage for hitting this item

    char min_rank;       // minimum rank to wear the item
    unsigned char alpha; // how opaque the item is drawn, 1..255; 0 = not set (opaque)
    unsigned int tint;   // 0xRRGGBB the item's sprite is multiplied by; 0 = none

    int t_bought; // 591
    int t_sold;   // 595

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
