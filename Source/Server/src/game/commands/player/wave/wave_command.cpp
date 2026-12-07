/*
 * WaveCommand (game/commands/player/wave/wave_command.h).
 */
#include "core/server.h"
#include "game/commands/player/wave/wave_command.h"

void WaveCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_WAVE;
}

const char *WaveCommand::summary() const
{
    return "you wave";
}

const char *WaveCommand::detail() const
{
    return "You wave. Not while the gods keep you quiet.";
}
