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
 * What merc.dat keeps between runs: the chat's history and word list, the
 * sound switches, the character's settings (pdata) and login key (okey),
 * and the display choices. A .moa file holds an account: the key and the
 * character's settings.
 *
 * merc.dat is the Borland client's file: its fields are written one after
 * the other in this order, pdata and okey as their packed records
 * (client.h pins their sizes); ui_classic was added at the end in 2026.
 */
#ifndef OPENMERC_CLIENT_SETTINGS_H
#define OPENMERC_CLIENT_SETTINGS_H

#include "core/client.h"

#define MWORD 2048 /* the chat's word list (tab completion) */

class Settings {
  public:
    char history[20][128] = {}; /* the chat's last lines (main.cpp) */
    int hist_len[20] = {};
    char words[MWORD][40] = {}; /* the words typed, for tab completion */
    int domusic = 0, dosound = 1;
    struct pdata pdata = {};
    struct key okey = {};
    int do_alpha = 2, do_shadow = 1;
    int ui_classic = 0; /* the original 800x600 interface (game/layout.cpp) */

    /* reads merc.dat from the current folder; a missing or short file gives
       the defaults (an older file without the display choices keeps the
       rest) */
    void load(void);
    /* writes merc.dat: a new copy beside it, put in place only when every
       byte was written, so a full disk never loses the old login key */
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
};

#endif
