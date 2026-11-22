/*
 * The ban list (svr_god.cpp): banned address ranges (the first three bytes
 * of addr) with who banned whom. Entries are numbered by position (god
 * commands and the console delete by number); a deleted entry keeps its
 * place with addr 0. maxban = one past the last position in use.
 * Stored by the Storage (storage.h): banlist.dat with DatStorage, the
 * bans table with SqliteStorage.
 */
#ifndef OPENMERC_BANS_H
#define OPENMERC_BANS_H

#define MAXBAN 250

struct ban
{
	char creator[80];
	char victim[80];

	unsigned int addr;
};

extern struct ban ban[MAXBAN];
extern int maxban;

/* banlist.dat in the data directory (DatStorage); 0 = no file / error */
int god_read_banlist(void);
int god_write_banlist(void);

#endif
