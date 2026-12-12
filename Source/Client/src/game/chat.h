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
 * The chat line being typed and the chat log's scrolling (main.cpp; engine.cpp
 * draws them). The lines typed before and the word list for tab completion
 * are saved with the settings (Settings::history, words).
 */
#ifndef OPENMERC_CLIENT_CHAT_H
#define OPENMERC_CLIENT_CHAT_H

#include "game/layout.h" /* UI_LOG_WIDTH */

#define XLL (22 * 10) /* chat log lines kept */

struct Chat {
    char input[128] = {};          /* the line being typed */
    int in_len = 0;                /* its length */
    int cur_pos = 0;               /* the caret */
    int view_pos = 0;              /* the first character shown */
    int hist_nr = 0;               /* the history line shown (0 = the line being typed) */
    int tabmode = 0, tabstart = 0; /* tab completion: on, and the word list's place */
    int logstart = 0;              /* lines scrolled back in the log */
    int logtimer = 0;              /* how long the scrolled-back log stays before it returns */
    int chat_open = 0;             /* modern layout: the chat line takes typing (Enter opens it) */

    /* the log (engine.cpp tlog): the newest line first */
    char logtext[XLL][UI_LOG_WIDTH] = {};
    char logfont[XLL] = {};
    int log_ready = 0; /* tlog has cleared it once */
};

#endif
