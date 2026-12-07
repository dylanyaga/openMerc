/*
 * IgnoreCommand (game/commands/player/ignore/ignore_command.h).
 */
#include "core/server.h"
#include "game/commands/player/ignore/ignore_command.h"
#include "game/commands/command_steps.h"

void IgnoreCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 0);
}

const char *IgnoreCommand::args() const
{
    return "[<player>]";
}

const char *IgnoreCommand::summary() const
{
    return "ignore tells and shouts";
}

const char *IgnoreCommand::detail() const
{
    return "Adds the player to your ignore list, or removes them: you no longer hear their #tell and #shout. Up to 10 "
           "names; #ignore alone shows the list.";
}
