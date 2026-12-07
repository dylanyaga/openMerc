/*
 * IignoreCommand (game/commands/player/iignore/iignore_command.h).
 */
#include "core/server.h"
#include "game/commands/player/iignore/iignore_command.h"
#include "game/commands/command_steps.h"

void IignoreCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 1);
}

const char *IignoreCommand::args() const
{
    return "[<player>]";
}

const char *IignoreCommand::summary() const
{
    return "ignore all their talk";
}

const char *IignoreCommand::detail() const
{
    return "Like #ignore, and you also stop hearing what they say or act out (#emote) near you. A list of its own, "
           "up to 10 names.";
}
