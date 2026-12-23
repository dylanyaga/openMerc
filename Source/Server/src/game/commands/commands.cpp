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
 * The # commands (and / ...) players, staff and gods type: who may use
 * which (command_allowed) and the lookup (Character::command): the first
 * command in chat_commands() (game/commands/chat_command.h) whose name the
 * typed word abbreviates (prefix()) and whose rank fits wins. Also the
 * Character methods only commands use.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/characters/depot.h"
#include "app/app.h"
#include "app/game.h"
#include "game/commands/commands.h"
#include "game/world/calendar.h"
#include "game/commands/chat_command.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/npc/conversation.h"
#include "game/skills/skill_driver.h"

void Character::show_time() const
{
    Character cn = *this;
    int hour, minute, day, month, year;

    hour = globals()->mdtime / (60 * 60);
    minute = (globals()->mdtime / 60) % 60;
    day = globals()->mdday % 28 + 1;
    month = globals()->mdday / 28 + 1;
    year = globals()->mdyear;

    cn.log(1, "It's %d:%02d on the %s of the %s month of the year %d.\n", hour, minute, ordinal(day).c_str(),
           ordinal(month).c_str(), year);
    cn.log(1, "It is %s.\n", season_name(season_of(globals()->mdday)));
}

void Character::effectlist() const
{
    Character cn = *this;

    for (int n = 1; n < MAXEFFECT; n++) {
        if (!Effect(n)->used) {
            continue;
        }
        if (const EffectKind *kind = effect_kind(Effect(n)->type)) {
            char details[64];

            kind->list_details(Effect(n), details, sizeof(details));
            cn.log(0, "%3d: %s %s\n", n, kind->name, details);
        } else {
            cn.log(0, "%3d: ?????? \n", n);
        }
    }
}

bool command_allowed(Who who, unsigned long long flags)
{
    bool f_gg = (flags & CF_GREATERGOD) != 0; // greater god
    bool f_c = (flags & CF_CREATOR) != 0;     // creator
    bool f_g = (flags & CF_GOD) != 0;         // god
    bool f_i = (flags & CF_IMP) != 0;         // imp
    bool f_s = (flags & CF_STAFF) != 0;       // staff
    bool f_p = (flags & CF_PLAYER) != 0;      // player
    bool f_u = (flags & CF_USURP) != 0;       // usurp
    bool f_m = !f_p;                          // mob
    bool f_sh = (flags & CF_SHUTUP) != 0;     // shutup
    bool f_gi = f_g || f_i;
    bool f_giu = f_gi || f_u;
    bool f_gius = f_giu || f_s;
    bool f_pol = (flags & (CF_POH_LEADER | CF_GOD)) != 0;

    switch (who) {
    case Who::anyone:
        return true;
    case Who::any_player:
        return !f_m;
    case Who::god:
        return f_g;
    case Who::god_imp:
        return f_gi;
    case Who::god_imp_usurp:
        return f_giu;
    case Who::god_imp_usurp_staff:
        return f_gius;
    case Who::greater_god:
        return f_gg;
    case Who::creator:
        return f_c;
    case Who::imp:
        return f_i;
    case Who::usurp:
        return f_u;
    case Who::not_shutup:
        return !f_sh;
    case Who::poh_leader:
        return f_pol;
    case Who::not_god:
        return !f_g;
    case Who::player_not_god:
        return !f_m && !f_g;
    case Who::god_player:
        return f_g && !f_m;
    }
    return false;
}

void Character::command(char *ptr) const
{
    int n, m;
    CommandArgs a;
    auto &arg = a.arg;
    auto &args = a.args;
    char *cmd;

    for (n = 0; n < 10; n++) {
        args[n] = NULL;
        arg[n][0] = 0;
    }

    for (n = 0; n < 10; n++) {
        m = 0;
        if (*ptr == '\"') {
            ptr++;
            while (*ptr && *ptr != '\"' && m < 39) {
                arg[n][m++] = *ptr++;
            }
            if (*ptr == '"') {
                ptr++;
            }
        } else {
            while (isalnum((unsigned char)*ptr) && m < 39) {
                arg[n][m++] = *ptr++;
            }
        }
        arg[n][m] = 0;
        while (isspace((unsigned char)*ptr)) {
            ptr++;
        }
        if (!*ptr) {
            break;
        }
        args[n] = ptr;
    }

    cmd = arg[0];
    strlower(cmd);

    for (const ChatCommand *e : chat_commands()) {
        if (prefix(cmd, e->name) && command_allowed(e->who, rec().flags)) {
            e->run(*this, a);
            return;
        }
    }
    log(0, "Unknown command #%s\n", cmd);
}
