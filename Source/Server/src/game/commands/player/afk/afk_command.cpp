/*
 * AfkCommand (game/commands/player/afk/afk_command.h).
 */
#include "core/server.h"
#include "game/commands/player/afk/afk_command.h"

void AfkCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).toggle_afk(args[0]);
}

const char *AfkCommand::args() const
{
    return "[<message>]";
}

const char *AfkCommand::summary() const
{
    return "away from keyboard";
}

const char *AfkCommand::detail() const
{
    return "Marks you as away. Who #tells you is told so, with your message (up to 48 characters) if you gave one. Say "
           "#afk again when you are back.";
}
