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
 * serve's start-up and the tick's last step (serve.cpp).
 */
#ifndef OPENMERC_SERVE_H
#define OPENMERC_SERVE_H

void compress_ticks(void);
void init_world(unsigned int seed, int write_pidfile);
/* from here on SIGINT, SIGTERM and SIGQUIT ask the game loop to leave (Game::run) */
void quit_on_signals(void);

#endif
