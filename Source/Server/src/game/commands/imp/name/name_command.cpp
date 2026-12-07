/*
 * NameCommand (game/commands/imp/name/name_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/name/name_command.h"
#include "game/do.h"
#include "game/god/god.h"

void NameCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_set_name(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

const char *NameCommand::args() const
{
    return "<char> <name>";
}

const char *NameCommand::summary() const
{
    return "rename a thrall";
}

const char *NameCommand::detail() const
{
    return "Renames one of your thralls (gods: any character); 3 to 35 characters.";
}
