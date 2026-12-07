/*
 * LightCommand (game/commands/creator/light/light_command.h).
 */
#include "core/server.h"
#include "game/commands/creator/light/light_command.h"

void LightCommand::run(Character c, CommandArgs &a) const
{
    game().populator.init_lights();
}

const char *LightCommand::summary() const
{
    return "recompute all lights";
}

const char *LightCommand::detail() const
{
    return "Recomputes the light of the whole map.";
}
