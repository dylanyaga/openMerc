/*
 * TavernCommand (game/commands/god/tavern/tavern_command.h).
 */
#include "core/server.h"
#include "game/commands/god/tavern/tavern_command.h"
#include "game/god/god.h"

void TavernCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_tavern(Character(cn));
}

const char *TavernCommand::summary() const
{
    return "log off at once";
}

const char *TavernCommand::detail() const
{
    return "Logs you off where you stand.";
}
