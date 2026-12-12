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
 * The # commands #help lists for this section: the gods' debugging commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "game/god/god.h"

namespace {

void do_stat(Character cn)
{
    cn.log(2, "items: %d/%d\n", globals()->item_cnt, MAXITEM);
    cn.log(2, "chars: %d/%d\n", globals()->character_cnt, MAXCHARS);
    cn.log(2, "effes: %d/%d\n", globals()->effect_cnt, MAXEFFECT);

    cn.log(2, "newmoon=%d\n", globals()->newmoon);
    cn.log(2, "fullmoon=%d\n", globals()->fullmoon);
    cn.log(2, "mdday=%d (%%28=%d)\n", globals()->mdday, globals()->mdday % 28);

    cn.log(2, "mayhem=%s, looting=%s, close=%s, cap=%s, speedy=%s\n", globals()->flags & GF_MAYHEM ? "yes" : "no",
           globals()->flags & GF_LOOTING ? "yes" : "no", globals()->flags & GF_CLOSEENEMY ? "yes" : "no",
           globals()->flags & GF_CAP ? "yes" : "no", globals()->flags & GF_SPEEDY ? "yes" : "no");
}

} // namespace

static void run_closenemey(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_CLOSEENEMY);
}

const ChatCommand closenemey_command{
        .name = "closenemey",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "toggle NPCs' nearest enemy",
        .detail = "When on, fighting NPCs turn to the nearest enemy.",
        .run = run_closenemey,
};

static void run_diffi(Character c, CommandArgs &a)
{
    auto &arg = a.arg;
    game().builder.set_level(atoi(arg[1]));
}

const ChatCommand diffi_command{
        .name = "diffi",
        .who = Who::god,
        .section = &god_debug_section,
        .args = "<level>",
        .summary = "level of new pentagrams",
        .detail = "The level pentagrams placed in build mode get (21 until set).",
        .run = run_diffi,
};

static void run_effect(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).effectlist();
}

const ChatCommand effect_command{
        .name = "effect",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "list the active effects",
        .detail = "Every effect in the game, by number.",
        .run = run_effect,
};

static void run_init(Character c, CommandArgs &a)
{
    int cn = c.nr();
    game().names.load_names();
    game().names.load_words();
    Character(cn).log(1, "Done.\n");
}

const ChatCommand init_command{
        .name = "init",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "reload the name filters",
        .detail = "Reads the bad-names and bad-words lists again.",
        .run = run_init,
};

static void run_pktcl(Character c, CommandArgs &a)
{
    game().command_stats.log();
}

const ChatCommand pktcl_command{
        .name = "pktcl",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "client commands to the log",
        .detail = "Writes how often each client command came in to the server log.",
        .run = run_pktcl,
};

static void run_pktcnt(Character c, CommandArgs &a)
{
    game().packet_stats.log();
}

const ChatCommand pktcnt_command{
        .name = "pktcnt",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "packet counts to the log",
        .detail = "Writes the bytes sent per packet type to the server log.",
        .run = run_pktcnt,
};

static void run_prof(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_PROF);
}

const ChatCommand prof_command{
        .name = "prof",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "toggle profiler reports",
        .detail = "Switches the profiler's reports to you on or off.",
        .run = run_prof,
};

static void run_speedy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_SPEEDY);
}

const ChatCommand speedy_command{
        .name = "speedy",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "toggle the load speed mode",
        .detail = "When on, the server sends less when it is heavily loaded.",
        .run = run_speedy,
};

static void run_stat(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_stat(Character(cn));
}

const ChatCommand stat_command{
        .name = "stat",
        .who = Who::god,
        .section = &god_debug_section,
        .summary = "server counts and flags",
        .detail = "Items, characters and effects in use, the moon, and the world flags.",
        .run = run_stat,
};
