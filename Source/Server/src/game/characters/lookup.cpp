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
 * Finding a character by name (god commands, tell, the console, the admin
 * tools). Declared in core/entity/character.h.
 */
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "core/server.h"
#include "core/entity.h"

Character Character::living_one(int temp)
{
    for (Character c : all()) {
        if (c->used == USE_ACTIVE && !c.is_body() && c->temp == temp) {
            return c;
        }
    }
    return Character();
}

/* CS, 991204: Match on partial names */
Character Character::find(const char *name)
{
    char matchname[100];
    int len;
    Character bestmatch;
    int quality = 0; // 1 = npc 2 = inactive plr 3 = active plr

    len = strlen(name);
    if (len < 2) {
        return Character();
    }
    snprintf(matchname, sizeof(matchname), "%-.90s", name);

    for (Character ch : Character::all()) {
        if (ch->used != USE_ACTIVE && ch->used != USE_NONACTIVE) {
            continue;
        }
        if (ch.is_body()) {
            continue;
        }
        if (strncasecmp(ch->name, matchname, len)) {
            continue;
        }
        if (strlen(ch->name) == (size_t)len) // perfect match
        {
            bestmatch = ch;
            break;
        }
        if (ch.is_played()) {
            if (ch->x != 0) // active plr
            {
                if (quality < 3) {
                    bestmatch = ch;
                    quality = 3;
                }
            } else // inactive plr
            {
                if (quality < 2) {
                    bestmatch = ch;
                    quality = 2;
                }
            }
        } else // NPC
        {
            if (quality < 1) {
                bestmatch = ch;
                quality = 1;
            }
        }
    }
    return bestmatch;
}

/* look up a character by name.
   special case "self" returns the looker. */
Character Character::find_named(const char *name) const
{
    if (!strcasecmp(name, "self")) {
        return *this;
    }
    return find(name);
}
