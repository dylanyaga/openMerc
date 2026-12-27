/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * A world made by the test: plain ground, and only the characters and items
 * the test builds, so a change to content/ (a map paint, a template's
 * values, a zone) cannot reach it. Tests of a mechanism start here; only
 * the content tests read the shipped world (OpenWorld, testutil.h).
 * Include after testutil.h and core/server.h (which has no include guard).
 *
 *     BlankWorld w;
 *     Character a = make_player({.name = "Ann", .x = ARENA_X, .y = ARENA_Y});
 *     Character b = make_npc({.name = "Rat", .x = ARENA_X + 2, .y = ARENA_Y});
 *     ...
 *     tick(3);
 *
 * A spec names only what the test cares about; every other field is zero or
 * the plain default noted below. Include after testutil.h.
 */
#ifndef OPENMERC_TESTS_FIXTURE_H
#define OPENMERC_TESTS_FIXTURE_H

#include <string>
#include <vector>

#include "listener.h"

/* the middle of the map: the tiles around it are plain ground */
constexpr int PLAIN_GROUND = 1008; /* the floor of a blank world */
constexpr int ARENA_X = 500;
constexpr int ARENA_Y = 500;

/* the templates the builders write: numbers no test or the code under test names */
constexpr int FIXTURE_CHAR_TEMPLATE = MAXTCHARS - 1;
constexpr int FIXTURE_ITEM_TEMPLATE = MAXTITEM - 1;

/* a private empty world as the current directory, closed and deleted afterwards */
struct BlankWorld {
    TempDir dir;
    Cwd cwd;

    BlankWorld();
    ~BlankWorld();
};

/* a blank world with an NPC (Bob) and a player (Ann) in it, open and on disk (world.db in its directory): for what works on the files */
struct SavedWorld {
    BlankWorld blank;

    SavedWorld();
};

struct CharSpec {
    const char *name = "Tester";
    unsigned long long flags = 0;                    /* CF_*, besides what make_player/make_npc add */
    unsigned int kindred = KIN_MERCENARY | KIN_MALE; /* KIN_* */
    int alignment = 0;
    int attrib = 10;                     /* every attribute's bare value */
    int skill = 0;                       /* every skill's bare value */
    int hp = 100, end = 100, mana = 100; /* the bare maximums; the character starts full */
    int special = 0;                     /* an NPC's NSP_* brain */
    int x = ARENA_X, y = ARENA_Y;
};

/* a character with CF_PLAYER on the map, its values worked out; no connection (see Listener) */
Character make_player(const CharSpec &spec);
/* an NPC, made from a template of the test's own; CF_RESPAWN is off, so nothing makes another */
Character make_npc(const CharSpec &spec);

struct ItemSpec {
    const char *name = "thing";
    unsigned long long flags = IF_TAKE;
    int driver = 0; /* IDR_* */
    unsigned int value = 0;
    unsigned short placement = 0; /* PL_* */
    int sprite = 1;               /* what is drawn; sprite_active when it is switched on (active) */
    int sprite_active = 0;
    int status = 0;    /* its animation frame */
    int x = 0, y = 0;  /* on the ground there, when carrier is not set */
    Character carrier; /* in its inventory instead */
};

/* an item made from a template of the test's own, on the ground or carried */
Item make_item(const ItemSpec &spec);

/* where a carried item sits: a backpack slot, a worn slot (WN_*) or the hand under the mouse cursor */
enum class Carried {
    pack,
    worn,
    hand
};

/* an item made from a template of the test's own and put exactly there (the slot is not checked: a test may put
   a ring in the head slot to see what the code says) */
Item carry_item(Character c, Carried where, int slot = 0, const ItemSpec &spec = {});

/* a template written for the code under test to make by its own number (IT_*, CT_*) */
void define_item_template(int temp, const ItemSpec &spec);
void define_rare_weapon(int temp); /* one there is only one of (Item::is_rare_weapon) */
void define_char_template(int temp, const CharSpec &spec);

/* everything c has in the hand, the pack and on the body says so itself: in use, carried by c, and on no tile */
[[nodiscard]] bool holds_well(Character c);

/* n ticks of the game (Game::step) */
void tick(int n = 1);

/* the next RANDOM(20) rolls n (the rolls after it are what they are) */
void next_roll(int n);

/* every message a client was sent since the last call, decoded, in order */
std::vector<merc_Envelope> messages(Listener &l);

/* what the Listener's player was told since the last call, one log line per entry */
std::vector<std::string> told(Listener &l);
/* the same as one text */
std::string all_told(Listener &l);

/* text has part in it */
[[nodiscard]] bool has(const std::string &text, const std::string &part);

/* a character's number, as a command takes it */
std::string num(Character c);

/* the spell pictures (SPELL_VISUAL_*) shown on this tile, or where c stands */
std::vector<int> pictures_at(int x, int y);
std::vector<int> pictures(Character c);

/* how many effects of this type (FX_*) there are */
int effects_of(int type);

#endif
