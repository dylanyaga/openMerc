/*
 * ClosenemeyCommand (game/commands/god_debug/closenemey/closenemey_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/closenemey/closenemey_command.h"
#include "game/god/god.h"

void ClosenemeyCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_CLOSEENEMY);
}

const char *ClosenemeyCommand::summary() const
{
    return "toggle NPCs' nearest enemy";
}

const char *ClosenemeyCommand::detail() const
{
    return "When on, fighting NPCs turn to the nearest enemy.";
}
