/*
 * InfraredCommand (game/commands/imp/infrared/infrared_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/infrared/infrared_command.h"
#include "game/god/god.h"

void InfraredCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INFRARED);
}

const char *InfraredCommand::args() const
{
    return "[<char>]";
}

const char *InfraredCommand::summary() const
{
    return "toggle seeing in the dark";
}

const char *InfraredCommand::detail() const
{
    return "The character sees in the dark, or no longer does.";
}
