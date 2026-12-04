#ifndef MERC_SLOTS_H
#define MERC_SLOTS_H

/* the fixed arrays of a character, the same sizes as in the server
   (gendefs.h): loops and slot checks use these names */
#define MAXSKILL  50 /* the skills (pl.skill has room for 100 on the wire) */
#define MAXATTRIB 5  /* attrib[]: braveness .. strength */
#define MAXINV    40 /* item[]: the backpack */
#define MAXWORN   20 /* worn[]: the equipment slots (WN_*) */
#define MAXSPELL  20 /* spell[]: active spells */

/* the shop and loot window: backpack, worn, hand, gold (62 slots; a depot
   has as many). MAXSHOP + n asks the server to look at slot n. */
#define MAXSHOP (MAXINV + MAXWORN + 2)

#endif
