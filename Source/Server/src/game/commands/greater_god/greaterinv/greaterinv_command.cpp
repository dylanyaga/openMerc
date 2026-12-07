/*
 * GreaterinvCommand (game/commands/greater_god/greaterinv/greaterinv_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/greaterinv/greaterinv_command.h"
#include "game/god/god.h"

void GreaterinvCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERINV);
}

const char *GreaterinvCommand::args() const
{
    return "<char>";
}

const char *GreaterinvCommand::summary() const
{
    return "toggle greater invis";
}

const char *GreaterinvCommand::detail() const
{
    return "Nobody sees the character at all; for yourself it also makes you invisible.";
}
