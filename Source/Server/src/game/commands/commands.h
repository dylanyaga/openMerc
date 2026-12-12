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
 * The # commands: the typed line split into words (CommandArgs), who may
 * use a command (Who, command_allowed) and #help (command_help.cpp). The
 * commands themselves are ChatCommand values (game/commands/chat_command.h,
 * which says how to add one); Character::command(line) runs one.
 */
#ifndef OPENMERC_GAME_COMMANDS_H
#define OPENMERC_GAME_COMMANDS_H

#include <string>

class Character;

/* the typed line, split: arg[n] the n-th word (arg[0] the command, in
   lower case; quotes keep spaces), args[n] the rest of the line after
   word n (nullptr past the end) */
struct CommandArgs {
    char arg[10][40];
    char *args[10];
};

/* who may use a command (the old do_command's f_ conditions) */
enum class Who {
    anyone,
    any_player,          /* not a mob: CF_PLAYER */
    god,                 /* CF_GOD */
    god_imp,             /* god or imp */
    god_imp_usurp,       /* god, imp or usurping */
    god_imp_usurp_staff, /* god, imp, usurping or staff */
    greater_god,         /* CF_GREATERGOD */
    creator,             /* CF_CREATOR */
    imp,                 /* CF_IMP */
    usurp,               /* CF_USURP */
    not_shutup,          /* not CF_SHUTUP */
    poh_leader,          /* Purple of Honour leader, or god */
    not_god,
    player_not_god,
    god_player, /* a god who is a player, not a usurped body */
};

/* whether a character with these flags may use a command for who */
bool command_allowed(Who who, unsigned long long flags);

struct ChatCommand;

/* #help (game/commands/command_help.cpp; topic empty or null: the list) */
void show_help(Character cn, const char *topic);
/* the list line of one command: "#name args", padded, the summary */
std::string help_line(const ChatCommand &c);
/* the command the typed word means for cn, found as the command lookup
   does; nullptr: no such command, or a guard (no help) */
const ChatCommand *help_for(Character cn, const char *word);

#endif
