/*
 * HelpCommand (game/commands/player/help/help_command.h).
 */
#include "core/server.h"
#include "game/commands/player/help/help_command.h"

void HelpCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    show_help(Character(cn), args[0]);
}

const char *HelpCommand::args() const
{
    return "[<command>]";
}

const char *HelpCommand::summary() const
{
    return "this list, or one command";
}

const char *HelpCommand::detail() const
{
    return "#help lists the commands you can use; #help <command> explains one.";
}
