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
 * The # commands #help lists for this section: the greater gods' commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "game/god/god.h"

static void run_creator_flag(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CREATOR);
}

const ChatCommand creator_flag_command{
        .name = "creator",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player>",
        .summary = "toggle creator rights",
        .detail = "Makes the player a creator, or no longer one.",
        .run = run_creator_flag,
};

static void run_greatergod_flag(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERGOD);
}

const ChatCommand greatergod_flag_command{
        .name = "greatergod",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player>",
        .summary = "toggle greater god",
        .detail = "Makes the player a greater god, or no longer one.",
        .run = run_greatergod_flag,
};

static void run_greaterinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERINV);
}

const ChatCommand greaterinv_command{
        .name = "greaterinv",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<char>",
        .summary = "toggle greater invis",
        .detail = "Nobody sees the character at all; for yourself it also makes you invisible.",
        .run = run_greaterinv,
};

static void run_lookdepot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    depot_look.show(Character(cn), arg[1]);
}

const ChatCommand lookdepot_command{
        .name = "lookdepot",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player>",
        .summary = "a player's depot",
        .detail = "The items in the player's depot, with their numbers (for #steal).",
        .run = run_lookdepot,
};

static void run_lookequip(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    equipment_look.show(Character(cn), arg[1]);
}

const ChatCommand lookequip_command{
        .name = "lookequip",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player>",
        .summary = "a player's worn items",
        .detail = "The items the player wears, with their numbers (for #steal).",
        .run = run_lookequip,
};

static void run_lookinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    inventory_look.show(Character(cn), arg[1]);
}

const ChatCommand lookinv_command{
        .name = "lookinv",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player>",
        .summary = "a player's backpack",
        .detail = "The items in the player's backpack, with their numbers (for #steal).",
        .run = run_lookinv,
};

static void run_steal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_steal(Character(cn), arg[1], arg[2]);
}

const ChatCommand steal_command{
        .name = "steal",
        .who = Who::greater_god,
        .section = &greater_god_section,
        .args = "<player> <item>",
        .summary = "take a player's item",
        .detail = "Moves the item (its number from #lookinv, #lookdepot or #lookequip) into your backpack.",
        .run = run_steal,
};
