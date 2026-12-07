/*
 * GargoyleCommand (game/commands/imp/gargoyle/gargoyle_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/gargoyle/gargoyle_command.h"
#include "game/god/god.h"

void GargoyleCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_gargoyle(Character(cn));
}

const char *GargoyleCommand::summary() const
{
    return "play a new gargoyle";
}

const char *GargoyleCommand::detail() const
{
    return "Makes a gargoyle and usurps it (#usurp). #exit to come back.";
}
