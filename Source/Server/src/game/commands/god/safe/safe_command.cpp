/*
 * SafeCommand (game/commands/god/safe/safe_command.h).
 */
#include "core/server.h"
#include "game/commands/god/safe/safe_command.h"
#include "game/god/god.h"

void SafeCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_SAFE);
}

const char *SafeCommand::args() const
{
    return "[<char>]";
}

const char *SafeCommand::summary() const
{
    return "toggle god safety";
}

const char *SafeCommand::detail() const
{
    return "A god who is not safe may attack anyone and be attacked by anyone.";
}
