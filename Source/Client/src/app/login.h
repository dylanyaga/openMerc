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
 * What the client logs in with besides the saved key (Settings::okey): the
 * setup screen's race and gender for a new character, the server template
 * they make, and the password typed for this session (never saved).
 */
#ifndef OPENMERC_CLIENT_LOGIN_H
#define OPENMERC_CLIENT_LOGIN_H

struct Login {
    int race = 0;          /* the setup screen's race 1..8, 0 = none chosen */
    int sex = 0;           /* 1 = male, 2 = female, 0 = none chosen */
    int race_template = 0; /* sent with the login: the template a new character asks for (setup_start) */
    char passwd[15] = {};  /* the account password, sent if set */
};

#endif
