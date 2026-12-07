/*
 * EmoteCommand (game/commands/player/emote/emote_command.h).
 */
#include "core/server.h"
#include "game/commands/player/emote/emote_command.h"
#include "game/commands/command_steps.h"

void EmoteCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

const char *EmoteCommand::args() const
{
    return "<text>";
}

const char *EmoteCommand::summary() const
{
    return "act something out";
}

const char *EmoteCommand::detail() const
{
    return "Everyone near you reads \"<your name> <text>.\", e.g. #emote smiles. The same as #me.";
}
