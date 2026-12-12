/*
 * The chat's scroll bar (modern layout): the skill list's arrows and track
 * from the frame, a green marker for where the chat is; only when the chat
 * holds more lines than it shows. client().chat.logstart: lines back from
 * the newest. log_scroll.cpp is the click, log_scroll_view.cpp the picture.
 */
#ifndef OPENMERC_LOG_SCROLL_H
#define OPENMERC_LOG_SCROLL_H

#include "game/panel.h"

int log_scroll_max(void);                      /* how many lines the chat can be scrolled back */
int log_scroll_mouse(int x, int y, int state); /* 1 = the click was the scroll bar's */

extern const Panel log_scroll_panel;

#endif
