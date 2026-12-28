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
 * What merc.toml keeps between runs: the chat's history and word list, the
 * sound switches, the character's settings (pdata) and login key (okey),
 * and the display choices. A .moa file holds an account: the key and the
 * character's settings, as the packed records (client.h pins their sizes).
 *
 * A client from before merc.toml kept the Borland merc.dat: when there is no
 * merc.toml, load() reads that once and writes the new file.
 */
#ifndef OPENMERC_CLIENT_SETTINGS_H
#define OPENMERC_CLIENT_SETTINGS_H

#include <stdio.h>

#include "core/client.h"

#define MWORD 2048 /* the chat's word list (tab completion) */

class Settings {
  public:
    char history[20][128] = {}; /* the chat's last lines (main.cpp) */
    int hist_len[20] = {};      /* how much of each line was typed (the rest of the 128 bytes is stale) */
    char words[MWORD][40] = {}; /* the words typed, for tab completion */
    int domusic = 0, dosound = 1;
    struct pdata pdata = {};
    int hide_trees = 0; /* as pdata.hide does for walls (pdata itself lies in the .moa files as it is) */
    struct key okey = {};

    /* reads merc.toml from the current folder; a missing or damaged file
       gives the defaults, a key the file lacks keeps its default */
    void load(void);
    /* writes merc.toml; a full disk never loses the old login key (app/text_file.h) */
    void save(void);

    enum class Moa {
        ok,
        cant_open,
        too_short,
        cant_write
    };
    /* a .moa file: the key, then the character's settings (a file with only
       the key, or a longer one, resets them); pdata.changed is set */
    Moa load_account(const char *name);
    Moa save_account(const char *name);

  private:
    void write(FILE *f) const;
};

#endif
