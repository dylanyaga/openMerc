/*
 * BuildCommand (game/commands/creator/build/build_command.h).
 */
#include "core/server.h"
#include "game/commands/creator/build/build_command.h"
#include "game/god/god.h"

void BuildCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_build(Character(cn), atoi(arg[1]));
}

const char *BuildCommand::args() const
{
    return "<mode>";
}

const char *BuildCommand::summary() const
{
    return "build mode";
}

const char *BuildCommand::detail() const
{
    return "Fills your backpack with building tools (0: map flags and grounds; other numbers: sets of walls and "
           "objects) and keeps your own items meanwhile. #build 0 in build mode ends it.";
}
