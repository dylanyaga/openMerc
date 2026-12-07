/*
 * GreatergodFlagCommand (game/commands/greater_god/greatergod_flag/greatergod_flag_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/greatergod_flag/greatergod_flag_command.h"
#include "game/god/god.h"

void GreatergodFlagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERGOD);
}

const char *GreatergodFlagCommand::args() const
{
    return "<player>";
}

const char *GreatergodFlagCommand::summary() const
{
    return "toggle greater god";
}

const char *GreatergodFlagCommand::detail() const
{
    return "Makes the player a greater god, or no longer one.";
}
