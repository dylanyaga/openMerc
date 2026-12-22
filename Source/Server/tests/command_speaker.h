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
 * A player who says # command lines on a blank world and hears what he is told.
 */
#ifndef OPENMERC_TESTS_COMMAND_SPEAKER_H
#define OPENMERC_TESTS_COMMAND_SPEAKER_H

#include <stdio.h>

#include <string>

#include "fixture.h"

/* a player, who can be told things, and who says lines */
struct Speaker {
    Listener ear;
    Character c;

    explicit Speaker(const CharSpec &spec = {}, int slot = MAXPLAYER - 1) : ear(slot), c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
    /* the line as typed after the #; what he is told */
    std::string say(const std::string &line)
    {
        char buf[300];

        snprintf(buf, sizeof(buf), "%s", line.c_str());
        c.command(buf);
        return all_told(ear);
    }
};

#endif
