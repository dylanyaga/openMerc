/*
 * ThrallCommand (game/commands/imp/thrall/thrall_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/thrall/thrall_command.h"
#include "game/god/god.h"

void ThrallCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_thrall(Character(cn), arg[1], arg[2]);
}

const char *ThrallCommand::args() const
{
    return "<name> [<rank>]";
}

const char *ThrallCommand::summary() const
{
    return "NPC copy as thrall";
}

const char *ThrallCommand::detail() const
{
    return "Makes a harmless copy of an NPC that follows and protects you for up to a week. The second word, a rank "
           "number or another part of the name, picks among NPCs of that name.";
}
