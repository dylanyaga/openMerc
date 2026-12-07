/*
 * SaveCommand (game/commands/god/save/save_command.h).
 */
#include "core/server.h"
#include "game/commands/god/save/save_command.h"
#include "game/god/god.h"

void SaveCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_save(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *SaveCommand::args() const
{
    return "<player>";
}

const char *SaveCommand::summary() const
{
    return "export a login file";
}

const char *SaveCommand::detail() const
{
    return "Writes <name>.moa into export_dir (server.conf), which the player loads in the client to get their "
           "account back.";
}
