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
 * Leaving the game (request_exit): the first exit click warns, the
 * second asks the server, which then ends the session (the refusal sets
 * do_exit); after the server's answer, or once maynotquit has counted
 * down, the next click quits.
 */
#ifndef OPENMERC_CLIENT_LOGOUT_H
#define OPENMERC_CLIENT_LOGOUT_H

#include "core/common.h" /* TICKS */

struct Logout {
    int do_exit = 0;            /* the server ended the session */
    int firstquit = 0;          /* the player was warned */
    int wantquit = 0;           /* the player asked the server (an Exit message) */
    int maynotquit = TICKS * 5; /* frames left before quitting is allowed without the server */

    void request_exit(void); /* the exit button's click (logout.cpp) */
};

#endif
