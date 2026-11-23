/*
 * Special NPC behaviours (chardata.h): an NPC whose NPD_SPECIAL slot is set
 * runs that driver instead of the generic one (driver.cpp), and one whose
 * NPD_SPECIALSUB slot is set may react first when it sees someone.
 * Adding one: write its handlers (npc.h) and add a row in npc_special.cpp.
 */
#ifndef OPENMERC_NPC_SPECIAL_H
#define OPENMERC_NPC_SPECIAL_H

/* NPD_SPECIAL: replaces npc_driver_high, npc_driver_low and npc_msg */
struct NpcSpecial {
    int (*high)(int cn);
    void (*low)(int cn);
    int (*msg)(int cn, int type, int dat1, int dat2, int dat3, int dat4);
};

/* NPD_SPECIALSUB: when the NPC sees co; 1 = handled (the generic
   reaction is skipped). Null for sub-drivers that are only checked as a
   property elsewhere (NSS_SHIVA, NSS_FLAME, NSS_UNIQUEWARN). */
struct NpcSpecialSub {
    int (*see)(int cn, int co);
};

/* nullptr for an unknown number */
const NpcSpecial *npc_special(int nr);
const NpcSpecialSub *npc_special_sub(int nr);

#endif
