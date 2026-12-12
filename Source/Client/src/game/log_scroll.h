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
 * The chat's scroll bar (modern layout): the skill list's arrows and track
 * from the frame, a green marker for where the chat is; only when the chat
 * holds more lines than it shows. client().chat.logstart: lines back from
 * the newest. log_scroll.cpp is the click, log_scroll_view.cpp the picture.
 */
#ifndef OPENMERC_LOG_SCROLL_H
#define OPENMERC_LOG_SCROLL_H

#include <vector>
#include "game/panel.h"

/* one line of the chat as drawn: a piece of entry `entry` (0 = the newest) */
struct LogLine {
    int entry, off, len;
};
/* the chat's lines cut to the chat's width, the newest first */
std::vector<LogLine> log_wrap(void);

int log_scroll_max(void);                      /* how many lines the chat can be scrolled back */
int log_scroll_mouse(int x, int y, int state); /* 1 = the click was the scroll bar's */

extern const Panel log_scroll_panel;

#endif
