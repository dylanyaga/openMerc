/*
 * GrolmCommand (game/commands/imp/grolm/grolm_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/grolm/grolm_command.h"
#include "game/god/god.h"

void GrolmCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_grolm(Character(cn));
}

const char *GrolmCommand::summary() const
{
    return "play a new grolm";
}

const char *GrolmCommand::detail() const
{
    return "Makes a grolm and usurps it (#usurp). #exit to come back.";
}
