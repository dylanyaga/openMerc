/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/named_flags.h"

const std::vector<NamedFlag> &item_flag_table()
{
    static const std::vector<NamedFlag> table = {
            {0, "MOVEBLOCK", "blocks walking"},
            {1, "SIGHTBLOCK", "blocks the line of sight"},
            {2, "TAKE", "can be picked up"},
            {3, "MONEY", "is money"},
            {4, "LOOK", "has a look text"},
            {5, "LOOKSPECIAL", "has a special look routine"},
            {6, "SPELL", "is a spell"},
            {7, "NOREPAIR", "cannot be repaired"},
            {8, "ARMOR", "a piece of armor"},
            {9, "USE", "can be used"},
            {10, "USESPECIAL", "has a special use routine"},
            {11, "SINGLEAGE", "does not use the second age even if active"},
            {12, "SHOPDESTROY", "destroyed when sold to a shop"},
            {13, "UPDATE", "updated from its template"},
            {14, "ALWAYSEXP1", "expires even when not lying in the open and when not active"},
            {15, "ALWAYSEXP2", "expires even when active"},
            {16, "WP_SWORD", "weapon: sword"},
            {17, "WP_DAGGER", "weapon: dagger"},
            {18, "WP_AXE", "weapon: axe"},
            {19, "WP_STAFF", "weapon: staff"},
            {20, "WP_TWOHAND", "weapon: two-handed sword"},
            {21, "USEDESTROY", "using it destroys the object"},
            {22, "USEACTIVATE", "can be turned on"},
            {23, "USEDEACTIVATE", "can be turned off"},
            {24, "MAGIC", "is magical"},
            {25, "MISC", "neither weapon nor armor nor magical"},
            {26, "REACTIVATE", "reactivates whenever it expires"},
            {27, "PERMSPELL", "permanent spell (may take mana to keep up)"},
            {28, "UNIQUE", "unique item"},
            {29, "DONATE", "auto-donated"},
            {30, "LABYDESTROY", "destroyed when leaving the labyrinth"},
            {31, "NOMARKET", "the price is not changed by the market"},
            {32, "HIDDEN", "hard to see, data[9] is the difficulty"},
            {33, "STEPACTION", "special routine when stepped on"},
            {34, "NODEPOT", "cannot be stored in the depot"},
            {35, "LIGHTAGE", "ages faster when exposed to light"},
            {36, "EXPIREPROC", "special procedure for expiring"},
            {37, "IDENTIFIED", "has been identified"},
            {38, "NOEXPIRE", "does not expire"},
            {39, "SOULSTONE", "enhanced by a soulstone"},
    };
    return table;
}

const std::vector<NamedFlag> &char_flag_table()
{
    static const std::vector<NamedFlag> table = {
            {0, "IMMORTAL", "will not suffer any damage"},
            {1, "GOD", "may issue #god commands"},
            {2, "CREATOR", "may use #build"},
            {3, "BUILDMODE", "does use #build"},
            {4, "RESPAWN", "will respawn after death - not for players"},
            {5, "PLAYER", "is a player"},
            {6, "NEWUSER", "new account created. player may change name"},
            {8, "NOTELL", "tell will only work on him if used by a god"},
            {9, "NOSHOUT", "shout will only work in him if used by a god"},
            {10, "MERCHANT", "will sell his inventory if looked at"},
            {11, "STAFF", "member of the staff"},
            {12, "NOHPREG", "no hp regeneration"},
            {13, "NOENDREG", "no end regeneration"},
            {14, "NOMANAREG", "no mana regeneration"},
            {15, "INVISIBLE", "character is completely invisible"},
            {16, "INFRARED", "sees in the dark"},
            {17, "BODY", "dead body"},
            {18, "NOSLEEP", "stay awake all the time"},
            {19, "UNDEAD", "is undead, can be killed with holy water"},
            {20, "NOMAGIC", "no magic zone"},
            {21, "STONED", "turned to stone due to lag"},
            {22, "USURP", "NPC is being played by player"},
            {23, "IMP", "may impersonate monsters"},
            {24, "SHUTUP", "player is unable to talk till next day"},
            {25, "NODESC", "player cannot change his description"},
            {26, "PROF", "profiler listing"},
            {27, "SIMPLE", "uses simple animation system (move, turn, 1 attack)"},
            {28, "KICKED", "player got kicked, may not login again for a certain time"},
            {29, "NOLIST", "dont list character in top ten"},
            {30, "NOWHO", "don't list character in #WHO"},
            {31, "SPELLIGNORE", "ignore spells cast on me"},
            {32, "CCP", "does not log out: an imp's own body while usurping (#usurp), or set by #ccp"},
            {33, "SAFE", "safety measures for gods"},
            {34, "NOSTAFF", "#stell will only work if flag off"},
            {35, "POH", "clan purples of honor"},
            {36, "POH_LEADER", "clan purples of honor"},
            {37, "THRALL", "is enthralled NPC"},
            {38, "LABKEEPER", "is labkeeper"},
            {39, "ISLOOTING", "is currently looting a grave"},
            {40, "GOLDEN", "is on \"golden list\" aka good player"},
            {41, "BLACK", "is on \"black list\" aka bad player"},
            {42, "PASSWD", "has passwd set"},
            {43, "UPDATE", "client side update needed"},
            {44, "SAVEME", "save this player to disk"},
            {45, "GREATERGOD", "greater god"},
            {46, "GREATERINV", "no one sees me, ever"},
    };
    return table;
}

uint64_t unnamed_flags(const std::vector<NamedFlag> &table, uint64_t flags)
{
    for (const NamedFlag &f : table) {
        flags &= ~(1ull << f.bit);
    }
    return flags;
}
