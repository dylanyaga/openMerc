/*
 * InvisibleCommand (game/commands/imp/invisible/invisible_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/invisible/invisible_command.h"
#include "game/god/god.h"

void InvisibleCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INVISIBLE);
}

const char *InvisibleCommand::args() const
{
    return "[<char>]";
}

const char *InvisibleCommand::summary() const
{
    return "toggle invisibility";
}

const char *InvisibleCommand::detail() const
{
    return "Makes the character invisible, or visible again. Only those of a higher level see an invisible "
           "character.";
}
