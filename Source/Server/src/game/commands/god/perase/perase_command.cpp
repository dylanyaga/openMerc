/*
 * PeraseCommand (game/commands/god/perase/perase_command.h).
 */
#include "core/server.h"
#include "game/commands/god/perase/perase_command.h"
#include "game/do.h"
#include "game/god/god.h"

void PeraseCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 1);
}

const char *PeraseCommand::args() const
{
    return "<player>";
}

const char *PeraseCommand::summary() const
{
    return "erase a player for good";
}

const char *PeraseCommand::detail() const
{
    return "Logs the player out and deletes the character.";
}
