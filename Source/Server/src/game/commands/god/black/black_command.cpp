/*
 * BlackCommand (game/commands/god/black/black_command.h).
 */
#include "core/server.h"
#include "game/commands/god/black/black_command.h"
#include "game/do.h"
#include "game/god/god.h"

void BlackCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_BLACK);
}

const char *BlackCommand::args() const
{
    return "<player>";
}

const char *BlackCommand::summary() const
{
    return "toggle the black list";
}

const char *BlackCommand::detail() const
{
    return "Players on the black list wait longer in the login queue (#cap).";
}
