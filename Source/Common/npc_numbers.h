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
 * The placed NPCs (their numbers in content/npcs/) that the server's code cannot do without: shared with Studio, which
 * says so before one is taken off the map. The other character templates the code names are in spawn_numbers.h and in the
 * server's core/numbers.h.
 */
#ifndef OPENMERC_COMMON_NPC_NUMBERS_H
#define OPENMERC_COMMON_NPC_NUMBERS_H

inline constexpr int CT_LGUARD = 15;
inline constexpr int CT_GATEKEEPER = 51;
inline constexpr int CT_PEACEKEEPER = 80;
inline constexpr int CT_GROLMWARRIOR = 137;
inline constexpr int CT_LIZARDWARRIOR = 156;
inline constexpr int CT_PRIEST = 180;
inline constexpr int CT_SPELLCASTER = 278;
inline constexpr int CT_KNIGHT = 315;
inline constexpr int CT_SKELETON = 458;
inline constexpr int CT_GOLEM_LAB7 = 462;
inline constexpr int CT_CANDLEGUARD = 518;
inline constexpr int CT_GOLEM_LAB8 = 845;
inline constexpr int CT_LIBRARIAN = 919;
inline constexpr int CT_MIRROR_GHOST = 968;
inline constexpr int CT_ICEGARGOYLE = 1164;

struct KnownNpc {
    int number;
    const char *without; /* what the game loses with it */
};
inline constexpr KnownNpc KNOWN_NPCS[] = {
        {CT_LGUARD, "nobody shouts when a player gains a rank"},
        {CT_GATEKEEPER, "nobody gets into the Final Test"},
        {CT_PEACEKEEPER, "god-fearing NPCs cannot call a Peacekeeper for help"},
        {CT_PRIEST, "nobody can join the Purple One"},
        {CT_CANDLEGUARD, "nobody takes the black candles"},
        {CT_MIRROR_GHOST, "the staff command #mirror does nothing"},
        {CT_GROLMWARRIOR, "part 1 of the Labyrinth cannot be finished"},
        {CT_LIZARDWARRIOR, "part 2 of the Labyrinth cannot be finished"},
        {CT_SPELLCASTER, "part 3 of the Labyrinth cannot be finished"},
        {CT_KNIGHT, "part 4 of the Labyrinth cannot be finished"},
        {CT_SKELETON, "part 6 of the Labyrinth cannot be finished"},
        {CT_GOLEM_LAB7, "part 7 of the Labyrinth cannot be finished"},
        {CT_GOLEM_LAB8, "part 8 of the Labyrinth cannot be finished"},
        {CT_LIBRARIAN, "part 9 of the Labyrinth cannot be finished"},
        {CT_ICEGARGOYLE, "part 10 of the Labyrinth cannot be finished"},
};

#endif
