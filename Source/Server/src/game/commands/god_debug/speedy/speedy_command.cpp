/*
 * SpeedyCommand (game/commands/god_debug/speedy/speedy_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/speedy/speedy_command.h"
#include "game/god/god.h"

void SpeedyCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_SPEEDY);
}

const char *SpeedyCommand::summary() const
{
    return "toggle the load speed mode";
}

const char *SpeedyCommand::detail() const
{
    return "When on, the server sends less when it is heavily loaded.";
}
