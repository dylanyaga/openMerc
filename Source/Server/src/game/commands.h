/*
 * The # commands: a constant table in game/commands.cpp, in the order the
 * old do_command checked them. Character::command(line) splits the line,
 * then takes the first entry whose name the typed word abbreviates and
 * whose rank fits (an entry without a handler stops the search: "Unknown
 * command").
 *
 * Adding a command: a handler in commands.cpp and a row in the table,
 * placed among the names with the same first letters (the order decides
 * what an abbreviation means), and its #help row in game/command_help.cpp
 * (same name and Who; tests/test_command_help.cpp fails without it).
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

struct GodCommand {
    const char *name;
    Who who;
    void (*run)(Character c, CommandArgs &a); /* nullptr: stop, unknown command */
};

extern const GodCommand god_commands[];
extern const int god_command_count;

/* whether a character with these flags may use a command for who */
bool command_allowed(Who who, unsigned long long flags);

/* #help (game/command_help.cpp): one row per god_commands[] row with a
   handler, same name and same who; the section is the #help list heading */
enum class HelpSection {
    player,
    poh_leader,
    staff,
    imp,
    god,
    god_debug,
    creator,
    greater_god
};

struct CommandHelp {
    const char *name;
    Who who;
    HelpSection section;
    const char *args;    /* "" or e.g. "<player> <text>" */
    const char *summary; /* the #help list line, after the name and args */
    const char *detail;  /* #help <command> */
};

extern const CommandHelp command_help[];
extern const int command_help_count;

/* #help (topic empty or null: the list) */
void show_help(Character cn, const char *topic);
/* the list line of one row: "#name args", padded, the summary */
std::string help_line(const CommandHelp &h);
/* the row the typed word means for cn, found as the command lookup does;
   nullptr: no such command */
const CommandHelp *help_for(Character cn, const char *word);

#endif
