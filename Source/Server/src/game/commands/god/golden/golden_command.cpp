/*
 * GoldenCommand (game/commands/god/golden/golden_command.h).
 */
#include "core/server.h"
#include "game/commands/god/golden/golden_command.h"
#include "game/do.h"
#include "game/god/god.h"

void GoldenCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_GOLDEN);
}

const char *GoldenCommand::args() const
{
    return "<player>";
}

const char *GoldenCommand::summary() const
{
    return "toggle the golden list";
}

const char *GoldenCommand::detail() const
{
    return "Players on the golden list get in first when the server is full (#cap) and log in even from banned "
           "networks.";
}
