/*
 * MeCommand (game/commands/player/me/me_command.h).
 */
#include "core/server.h"
#include "game/commands/player/me/me_command.h"
#include "game/commands/command_steps.h"

void MeCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

const char *MeCommand::args() const
{
    return "<text>";
}

const char *MeCommand::summary() const
{
    return "act something out";
}

const char *MeCommand::detail() const
{
    return "The same as #emote.";
}
