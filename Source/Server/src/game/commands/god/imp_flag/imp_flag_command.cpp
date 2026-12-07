/*
 * ImpFlagCommand (game/commands/god/imp_flag/imp_flag_command.h).
 */
#include "core/server.h"
#include "game/commands/god/imp_flag/imp_flag_command.h"
#include "game/god/god.h"

void ImpFlagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMP);
}

const char *ImpFlagCommand::args() const
{
    return "<player>";
}

const char *ImpFlagCommand::summary() const
{
    return "toggle imp rights";
}

const char *ImpFlagCommand::detail() const
{
    return "Makes the player an imp, or no longer one.";
}
