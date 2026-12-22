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
 * The fixed arrays of a character, the same in both programs and on the
 * wire: loops and slot checks use these names, never the bare numbers.
 * Shared by the server and the client.
 */
#ifndef OPENMERC_COMMON_SIZES_H
#define OPENMERC_COMMON_SIZES_H

/* the window of tiles a client is shown, around its character (who stands on tile TILEX/2, TILEY/2): the
   server sends it and the client draws it; both sides' loops, indexes (x + y * TILEX) and the isometric
   placement are written from these two */
inline constexpr int VIEWX = 50; /* the part of it a player sees: the window (a diamond on the screen) */
inline constexpr int VIEWY = 50;
inline constexpr int VIEW_MARGIN = 3; /* tiles sent around the window, drawn but clipped away, so tiles are
                                         already there when the window scrolls onto them (no pop-in) */
inline constexpr int TILEX = VIEWX + 2 * VIEW_MARGIN;
inline constexpr int TILEY = VIEWY + 2 * VIEW_MARGIN;

/* the most one tick's messages to a client add up to, before compression: the server's buffer and the client's
   inflate buffer (the first update of the whole TILEX x TILEY grid is about 50 KB; the buffers were 64 KB) */
inline constexpr int MAX_TICK_BYTES = 256 * 1024;

inline constexpr int TICKS = 18; /* game ticks in a second */

inline constexpr int MAXSKILL = 50;   /* skill[] */
inline constexpr int MAXCHDATA = 100; /* data[]: the old slots, migration only */
inline constexpr int MAXCHTEXT = 10;  /* text[]: phrase slots (NPC texts, a player's AFK message) */
inline constexpr int MAXATTRIB = 5;   /* attrib[]: braveness .. strength */
inline constexpr int MAXINV = 40;     /* item[]: the backpack */
inline constexpr int MAXWORN = 20;    /* worn[]: the equipment slots (WN_*) */
inline constexpr int MAXSPELL = 20;   /* spell[]: active spells */

/* the attributes, attrib[AT_*] */
inline constexpr int AT_BRAVE = 0;
inline constexpr int AT_WILL = 1;
inline constexpr int AT_INT = 2;
inline constexpr int AT_AGIL = 3;
inline constexpr int AT_STREN = 4;

inline constexpr const char *attrib_name[MAXATTRIB] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};

/* the parts of a character's stat (attrib[AT_][], skill[SK_][], hp[], end[], mana[]); a stat is STAT_PARTS numbers,
   stored and on the wire */
enum StatPart {
    ST_BARE = 0,       /* the bare value, 0 = unknown */
    ST_PRESET = 1,     /* the preset modifier: depends on the race or the NPC */
    ST_MAX = 2,        /* the race's maximum */
    ST_DIFFICULTY = 3, /* the race's difficulty to raise it (0 = not raisable, 1 = easy ... 10 = hard) */
    ST_TOTAL = 4,      /* the total value */
};
inline constexpr int STAT_PARTS = ST_TOTAL + 1;

/* the slots a trade names (the shop and loot windows): the backpack, the
   worn slots, the hand, the gold (62; a depot has as many). MAXSHOP + n
   asks the server to look at slot n instead of taking it. */
inline constexpr int MAXSHOP = MAXINV + MAXWORN + 2;

#endif
