/*
 * MayhemCommand (game/commands/god/mayhem/mayhem_command.h).
 */
#include "core/server.h"
#include "game/commands/god/mayhem/mayhem_command.h"
#include "game/god/god.h"

void MayhemCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_MAYHEM);
}

const char *MayhemCommand::summary() const
{
    return "toggle mayhem";
}

const char *MayhemCommand::detail() const
{
    return "When on, NPCs fight better and players regenerate as on a new moon.";
}
