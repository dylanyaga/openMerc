/*
 * UsurpCommand (game/commands/imp/usurp/usurp_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/usurp/usurp_command.h"
#include "game/do.h"
#include "game/god/god.h"

void UsurpCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_usurp(Character(cn), Character(dbatoi(arg[1])));
}

const char *UsurpCommand::args() const
{
    return "<NPC>";
}

const char *UsurpCommand::summary() const
{
    return "play an NPC";
}

const char *UsurpCommand::detail() const
{
    return "You play the NPC; your own body waits, away, out of the world. #exit to come back.";
}
