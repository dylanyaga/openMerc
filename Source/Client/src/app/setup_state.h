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
 * What the setup screen remembers while it runs (app().setup): which field has
 * the keyboard, the chosen sound/shadow/layout options, the mouse, the button
 * held down, and the connect thread's status and message of the day (behind
 * a mutex: the thread writes them, the screen reads them).
 */
#ifndef OPENMERC_SETUP_STATE_H
#define OPENMERC_SETUP_STATE_H

struct SetupState {
    int active = 0;
    int focus = 0; /* F_NAME */
    int opsound = 0, opshadow = 0, opclassic = 0;
    volatile int close_requested = 0;
    int mouse_x = -1, mouse_y = -1;
    int pressed = -1; /* button held down, acts on release */
    void *lock = nullptr;
    char status[256] = "STATUS: OK";
    char motd[256] = "";
};

#endif
