/*
 * Finding a character by name (god commands, tell, the console, the admin
 * tools). Declared in core/entity/character.h.
 */
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "core/server.h"
#include "core/entity.h"

/* CS, 991204: Match on partial names */
Character Character::find(const char *name)
{
    int n;
    char matchname[100];
    int len;
    int bestmatch = 0;
    int quality = 0; // 1 = npc 2 = inactive plr 3 = active plr

    len = strlen(name);
    if (len < 2) {
        return Character();
    }
    sprintf(matchname, "%-.90s", name);

    for (n = 1; n < MAXCHARS; n++) {
        Character ch(n);
        if (ch->used != USE_ACTIVE && ch->used != USE_NONACTIVE) {
            continue;
        }
        if (ch->flags & CF_BODY) {
            continue;
        }
        if (strncasecmp(ch->name, matchname, len)) {
            continue;
        }
        if (strlen(ch->name) == (size_t)len) // perfect match
        {
            bestmatch = n;
            break;
        }
        if (ch->flags & (CF_PLAYER | CF_USURP)) {
            if (ch->x != 0) // active plr
            {
                if (quality < 3) {
                    bestmatch = n;
                    quality = 3;
                }
            } else // inactive plr
            {
                if (quality < 2) {
                    bestmatch = n;
                    quality = 2;
                }
            }
        } else // NPC
        {
            if (quality < 1) {
                bestmatch = n;
                quality = 1;
            }
        }
    }
    return Character(bestmatch);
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
