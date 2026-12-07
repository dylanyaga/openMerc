/*
 * ShutupCommand (game/commands/staff/shutup/shutup_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/shutup/shutup_command.h"
#include "game/god/god.h"

void ShutupCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_shutup(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *ShutupCommand::args() const
{
    return "<char>";
}

const char *ShutupCommand::summary() const
{
    return "toggle someone's voice";
}

const char *ShutupCommand::detail() const
{
    return "Stops the character from talking, telling and shouting until the next Astonian day, or lets them again. "
           "Imps are told when staff use it.";
}
