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
 * The purse (modern layout): a table with a pile of gold and a pile of
 * silver and the amounts the character has. Clicking a pile opens a small
 * window to take an amount of gold and silver onto the mouse cursor, never
 * more than the character has (the server checks too: CL_CMD_INV 2).
 * The classic interface keeps the original coin buttons.
 *
 * Purse is the state and what clicks and keys mean (client().purse); the
 * drawing is purse_view.cpp (purse_panel and purse_dialog_panel).
 */
#ifndef OPENMERC_PURSE_H
#define OPENMERC_PURSE_H

#include "game/panel.h"

/* the window's parts, relative to UI_DIALOG */
struct PursePart {
    int x, y, w, h;
};

class Purse {
  public:
    enum Part {
        F_GOLD,
        F_SILVER,
        B_TAKE,
        B_CANCEL,
        PARTS
    };
    static constexpr PursePart parts[PARTS] = {
            {60, 50, 72, 14},  /* F_GOLD */
            {200, 50, 40, 14}, /* F_SILVER */
            {50, 80, 80, 18},  /* B_TAKE */
            {150, 80, 80, 18}, /* B_CANCEL */
    };

    bool open = false; /* the window */
    int focus = F_GOLD;
    int gold = 0, silver = 0; /* the amounts typed */
    int hover = -1;           /* the button under the mouse */

    bool active() const /* the window is open: it takes all input */
    {
        return open;
    }
    int mouse(int x, int y, int state);         /* the table: 1 = the click was the purse's */
    void dialog_mouse(int x, int y, int state); /* while open */
    void character(int c);                      /* typed characters while open (Enter takes) */
    void key(int vk);                           /* keys while open: Esc, Tab, Backspace */

  private:
    bool in_part(int p, int x, int y) const;
    void clamp();
    void take();
};

extern const Panel purse_panel;        /* the table (modern) */
extern const Panel purse_dialog_panel; /* the window over the world, while open */

#endif
