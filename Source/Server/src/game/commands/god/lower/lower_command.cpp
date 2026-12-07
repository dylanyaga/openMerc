/*
 * LowerCommand (game/commands/god/lower/lower_command.h).
 */
#include "core/server.h"
#include "game/commands/god/lower/lower_command.h"
#include "game/god/god.h"

void LowerCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    ExpLower().apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

const char *LowerCommand::args() const
{
    return "<char> <exp>";
}

const char *LowerCommand::summary() const
{
    return "take experience";
}

const char *LowerCommand::detail() const
{
    return "Takes that much experience from the character; they are told.";
}
