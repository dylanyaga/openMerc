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
 * The message of the day (motd.h).
 */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"

void MessageOfTheDay::load(void)
{
    int handle, len;

    handle = open("mod.txt", O_RDONLY);
    if (handle != -1) {
        len = read(handle, text, 130);
        text[len] = 0;
        close(handle);
    } else {
        strcpy(text, "Live long and prosper!");
    }
}

void MessageOfTheDay::send(int nr) const
{
    int n;
    unsigned char buf[16] = {};

    for (n = 0; n < 8; n++) {
        buf[0] = SV_MOD1 + n;
        memcpy(buf + 1, text + n * 15, 15);
        csend(nr, buf, 16);
    }
}
