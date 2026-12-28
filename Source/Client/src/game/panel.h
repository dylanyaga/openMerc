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
 * A panel of the game screen, as two parts that never mix: what a click on it
 * means (state and commands, no drawing) and how it looks (reads the state,
 * draws through app().renderer). Each panel is one const object listed in
 * ui_panels (panel.cpp); its place is client().layout.panels[id], not part of
 * the object. A later renderer that draws on a GPU replaces only the draw parts.
 *
 * A window over the world (the purse's) is a panel too: `active` says whether
 * it is open, `overlay` draws it after the others, and `modal` makes it take
 * every click and key while it is open.
 */
#ifndef OPENMERC_PANEL_H
#define OPENMERC_PANEL_H

struct Panel {
    int id; /* UI_* of layout.h: whose rectangle it uses */
    int (*mouse)(int x, int y,
                 int state);            /* 1 = the click was this panel's; sets the cursor and highlight; null = none */
    void (*draw)(void);                 /* the panel's picture on the world's canvas */
    bool (*active)(void) = nullptr;     /* shown at all (null = always) */
    bool overlay = false;               /* drawn after the panels, over the world */
    bool modal = false;                 /* while active, takes all the mouse and keys */
    void (*key)(int vk) = nullptr;      /* a key pressed (modal panels) */
    void (*character)(int c) = nullptr; /* a character typed (modal panels) */
    bool always = false;                /* there also before the game has started and when it is over (the chat) */

    bool is_active() const
    {
        return !active || active();
    }
};

/* every panel (panel.cpp), in the order they are drawn */
extern const Panel *const ui_panels[];
extern const int ui_panel_count;

const Panel *modal_panel(void);            /* the open window that takes all input, or null */
void draw_overlays(void);                  /* the open windows, over everything */
void draw_panels(int game_started);        /* the panels that are not windows, in the table's order */
int panels_mouse(int x, int y, int state); /* the first of them that takes the click (1), in the table's order */

#endif
