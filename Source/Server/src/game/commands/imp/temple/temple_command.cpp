/*
 * TempleCommand (game/commands/imp/temple/temple_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/temple/temple_command.h"
#include "game/god/god.h"

void TempleCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "800", "800");
}

const char *TempleCommand::summary() const
{
    return "go to 800,800";
}

const char *TempleCommand::detail() const
{
    return "Takes you to the position 800,800.";
}
