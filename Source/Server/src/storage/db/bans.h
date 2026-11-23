/*
 * The ban list (god.cpp): banned address ranges (the first three bytes
 * of addr) with who banned whom. Entries are numbered by position (god
 * commands and the console delete by number); a deleted entry keeps its
 * place with addr 0. maxban = one past the last position in use.
 * Stored by the Storage (storage.h) in world.db's bans table.
 */
#ifndef OPENMERC_BANS_H
#define OPENMERC_BANS_H

#define MAXBAN 250

struct ban {
    char creator[80];
    char victim[80];

    unsigned int addr;
};

extern struct ban ban[MAXBAN];
extern int maxban;

/* an old world's banlist.dat in the data directory (import-dat: maxban,
   then the whole array); 0 = no file */
int god_read_banlist(void);

#endif
