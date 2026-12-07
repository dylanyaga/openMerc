/*
 * NowhoCommand (game/commands/imp/nowho/nowho_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/nowho/nowho_command.h"
#include "game/god/god.h"

void NowhoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_NOWHO);
}

const char *NowhoCommand::args() const
{
    return "[<char>]";
}

const char *NowhoCommand::summary() const
{
    return "toggle hidden from #who";
}

const char *NowhoCommand::detail() const
{
    return "Hides the character from players' #who, or lists them again.";
}
