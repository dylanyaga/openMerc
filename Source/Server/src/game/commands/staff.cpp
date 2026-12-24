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
 * The # commands #help lists for this section: the staff's commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "app/game_log.h"
#include "game/god/god.h"

namespace {

void do_stell(Character cn, char *text)
{
    if (!text) {
        cn.log(0, "Staff-Tell. Yes. staff-tell it will be. But what do you want to tell the other staff members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to staff-tell, but you only produce a croaking sound.\n");
        return;
    }

    game().announcer.staff(2, "%.30s staff-tells: \"%.200s\"\n", cn->name, text);

    if (cn.is_player()) {
        chlog(cn.nr(), "staff-tells \"%s\"", text);
    }
}

} // namespace

static void run_announce(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    if (!args[0]) {
        c.log(0, "Announce. Yes. An announcement it will be. But what do you want to tell all players?\n");
        return;
    }
    game().announcer.announce(Character(cn), Character(cn), "%s\n", args[0]);
}

const ChatCommand announce_command{
        .name = "announce",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "<text>",
        .summary = "message to all players",
        .detail = "Every player reads the text, in green.",
        .run = run_announce,
};

static void run_caution(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    if (!args[0]) {
        c.log(0, "Caution. Yes. A warning it will be. But what do you want to warn all players of?\n");
        return;
    }
    game().announcer.caution(Character(cn), Character(cn), "%s\n", args[0]);
}

const ChatCommand caution_command{
        .name = "caution",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "<text>",
        .summary = "warning to all players",
        .detail = "Every player reads the text, in red.",
        .run = run_caution,
};

static void run_info(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_info(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const ChatCommand info_command{
        .name = "info",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "[<char>]",
        .summary = "a character's stats",
        .detail = "Rank, hit points, endurance, mana, speed and money; imps and gods see more (kills, luck, online "
                  "time). "
                  "Staff can look up players only, and nobody but gods can look up a god.",
        .run = run_info,
};

static void run_look(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).look_at(Character(Character(cn).char_from_arg(arg[1])), 1, 0, 0);
}

const ChatCommand look_command{
        .name = "look",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "[<char>]",
        .summary = "look at a character",
        .detail = "Shows the character as if you clicked on them, from anywhere.",
        .run = run_look,
};

static void run_shutup(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_shutup(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const ChatCommand shutup_command{
        .name = "shutup",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "<char>",
        .summary = "toggle someone's voice",
        .detail = "Stops the character from talking, telling and shouting until the next Astonian day, or lets them "
                  "again. "
                  "Imps are told when staff use it.",
        .run = run_shutup,
};

static void run_staff_who(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_who(Character(cn));
}

const ChatCommand staff_who_command{
        .name = "who",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .summary = "players, with numbers",
        .detail = "Lists the players online with their character numbers, experience and area. Imps and gods also see "
                  "hidden players, usurped NPCs and invisible characters below their level.",
        .run = run_staff_who,
};

static void run_stell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_stell(Character(cn), args[0]);
}

const ChatCommand stell_command{
        .name = "stell",
        .who = Who::god_imp_usurp_staff,
        .section = &staff_section,
        .args = "<text>",
        .summary = "tell all staff",
        .detail = "Sends the text to every staff member, imp and god (unless they turned it off with #nostaff).",
        .run = run_stell,
};
