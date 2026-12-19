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
 * The values of an NPC's special driver (npc.special) and sub-driver
 * (npc.special_sub). They are part of the world (world.db, content/): never
 * renumber.
 */
#ifndef OPENMERC_NPC_SPECIAL_H
#define OPENMERC_NPC_SPECIAL_H

/* values of npc.special: special drivers that replace the generic NPC AI */
enum {
    NSP_NONE = 0,
    NSP_STUNRUN = 1,    /* stunrun.cpp: Grolmy */
    NSP_CITYATTACK = 2, /* cityattack.cpp: the monsters attacking the city */
    NSP_MALTE = 3,      /* npc_malte.cpp */
};

/* values of npc.special_sub: extra behaviour on top of the generic NPC AI */
enum {
    NSS_NONE = 0,
    NSS_OUTPOSTGUARD = 1, /* city guard: shouts "monsters approaching the outpost" */
    NSS_SHIVA = 2,        /* Shiva */
    NSS_CITYGUARD = 3,    /* city guard: shouts "monsters approaching the city" */
    NSS_FLAME = 4,        /* flames: generic attack on sight */
    NSS_UNIQUEWARN = 5,   /* guard that warns about unique items */
};

#endif
