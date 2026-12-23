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
 * The chat: the log's lines and how far it is scrolled back, and the line
 * being typed with its keys, the lines typed before it and the completion of
 * words. No drawing here (log_view.cpp, log_scroll_view.cpp do it). The lines
 * typed before and the words are saved with the settings (Settings::history,
 * words).
 */
#ifndef OPENMERC_CLIENT_CHAT_H
#define OPENMERC_CLIENT_CHAT_H

#include <vector>

#include "game/layout.h" /* UI_LOG_WIDTH */

#define XLL (22 * 10) /* chat log lines kept */

/* one line of the chat as drawn: a piece of entry `entry` (0 = the newest) */
struct LogLine {
    int entry, off, len;
};

struct Chat {
    static constexpr int MAX_TYPED = 115; /* characters a line may have */

    char input[128] = {};          /* the line being typed */
    int in_len = 0;                /* its length */
    int cur_pos = 0;               /* the caret */
    int view_pos = 0;              /* the first character shown */
    int hist_nr = 0;               /* the history line shown (0 = the line being typed) */
    int tabmode = 0, tabstart = 0; /* word completion: on, and the word list's place */
    int logstart = 0;              /* lines scrolled back in the log */
    int logtimer = 0;              /* how long the scrolled-back log stays before it returns */
    int chat_open = 0;             /* the chat line takes typing (Enter opens it) */

    /* the log, the newest line first */
    char logtext[XLL][UI_LOG_WIDTH] = {};
    char logfont[XLL] = {};

    /* the log as lines of the chat's width (log_wrap); width 0 = to be worked out again */
    std::vector<LogLine> wrapped;
    int wrapped_width = 0;

    /* one entry of the log, as the server sent it (up to UI_LOG_WIDTH - 1 characters): it is cut to the window's
       width when it is drawn (log_wrap), so a resized window wraps the old text again */
    void add(const char *text, char font);
    /* the log so many lines back (towards the newest: < 0), within what there is; it returns by itself after a while */
    void scroll(int lines);
    /* a frame has gone by: the log goes back to its newest lines when its time is over */
    void tick(void);

    void open(void);       /* Enter: the line takes typing from now on */
    void close(void);      /* Esc: the line is closed, what was typed is forgotten, the log shows its newest lines */
    void type(int c);      /* a character typed into the open line */
    bool edit_key(int vk); /* a key that edits the open line (Backspace, arrows, Tab ...): true = it was one */
    void send(void);       /* Enter in the open line: it is said and closed */

  private:
    void insert(char c);
    void erase_at(int pos);
    void end_completion(bool keep_word);
    void complete_word(void);
    void show_history(int nr);
};

/* a line of the log in the client's own words, with printf formatting (font: 0 red, 1 yellow, 2 green, 3 blue) */
void xlog(char font, const char *format, ...) __attribute__((format(printf, 2, 3)));

#endif
