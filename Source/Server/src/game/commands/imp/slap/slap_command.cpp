/*
 * SlapCommand (game/commands/imp/slap/slap_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/slap/slap_command.h"
#include "game/god/god.h"

void SlapCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_slap(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *SlapCommand::args() const
{
    return "<char>";
}

const char *SlapCommand::summary() const
{
    return "slap someone";
}

const char *SlapCommand::detail() const
{
    return "Costs the character 5 hit points, endurance and mana; everyone near sees it.";
}
