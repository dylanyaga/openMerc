/*
 * AnnounceCommand (game/commands/staff/announce/announce_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/announce/announce_command.h"

void AnnounceCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.announce(Character(cn), Character(cn), "%s\n", args[0]);
}

const char *AnnounceCommand::args() const
{
    return "<text>";
}

const char *AnnounceCommand::summary() const
{
    return "message to all players";
}

const char *AnnounceCommand::detail() const
{
    return "Every player reads the text, in green.";
}
