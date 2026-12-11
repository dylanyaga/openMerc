/*
 * The chat line being typed and the chat log's scrolling (main.cpp; engine.cpp
 * draws them). The lines typed before and the word list for tab completion
 * are saved with the settings (Settings::history, words).
 */
#ifndef OPENMERC_CLIENT_CHAT_H
#define OPENMERC_CLIENT_CHAT_H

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
};

#endif
