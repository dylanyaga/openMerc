/*
 * GodPurpleCommand (game/commands/god/god_purple/god_purple_command.h).
 */
#include "core/server.h"
#include "game/commands/god/god_purple/god_purple_command.h"
#include "game/god/god.h"

void GodPurpleCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_purple(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *GodPurpleCommand::args() const
{
    return "[<char>]";
}

const char *GodPurpleCommand::summary() const
{
    return "toggle purple (PK)";
}

const char *GodPurpleCommand::detail() const
{
    return "Makes the character a player killer of the Purple One, or no longer one.";
}
