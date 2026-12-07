/*
 * GodImmortalCommand (game/commands/god/god_immortal/god_immortal_command.h).
 */
#include "core/server.h"
#include "game/commands/god/god_immortal/god_immortal_command.h"
#include "game/god/god.h"

void GodImmortalCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMMORTAL);
}

const char *GodImmortalCommand::args() const
{
    return "[<char>]";
}

const char *GodImmortalCommand::summary() const
{
    return "toggle immortal";
}

const char *GodImmortalCommand::detail() const
{
    return "Makes the character immortal, or mortal again.";
}
