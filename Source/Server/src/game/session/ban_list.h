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
 * The ban list: banned address ranges (the first three bytes of addr) with
 * who banned whom. Entries are numbered by position (god commands and the
 * console delete by number); a deleted entry keeps its place with addr 0.
 * size() = one past the last position in use.
 *
 * One BanList belongs to the Game (game().bans). The Storage keeps it in
 * world.db's bans table (BansTable, globals_db.h); the god commands and the
 * console's ban functions that change it are below.
 */
#ifndef OPENMERC_BAN_LIST_H
#define OPENMERC_BAN_LIST_H

#include <string>
#include <vector>

class Character;

#define MAXBAN 250

struct ban {
    char creator[80];
    char victim[80];

    unsigned int addr;
};

class BanList {
  public:
    int size(void) const
    {
        return max_;
    }
    /* entry n (unchecked: 0 <= n < MAXBAN) */
    const struct ban &at(int n) const
    {
        return list_[n];
    }

    /* addr's class C net is on the list */
    bool is_banned(int addr) const;

    /* one entry for addr's class C net, in the first free place: 1 = added,
	   0 = already banned, -1 = list full */
    int add(const char *creator, const char *victim, unsigned int addr);
    /* entry n (unchecked, 0 <= n < MAXBAN) set; size() grows to cover it */
    void set(int n, const char *creator, const char *victim, unsigned int addr);
    /* entry n deleted (unchecked); its place stays */
    void unban(int n)
    {
        list_[n].addr = 0;
    }
    /* no entries */
    void clear(void);

    /* an old world's banlist.dat in the current directory (import-dat:
	   size, then the whole array); false = no file */
    bool read_old_file(void);

    /* the list as bytes: size(), then the whole array (BansTable) */
    std::vector<unsigned char> bytes(void) const;

  private:
    int max_ = 0;
    struct ban list_[MAXBAN] = {};
};

/* the god commands: ban every net co was seen from, delete entry nr, list the entries */
void god_add_ban(Character cn, Character co);
void god_del_ban(Character cn, int nr);
void god_list_ban(Character cn);

/* the same for the server console: msg says what was done */
int ban_character(const char *creator, int co, std::string &msg);
int ban_address(const char *creator, unsigned int addr, std::string &msg);
bool ban_remove(int nr);
std::vector<std::string> ban_list(void);

#endif
