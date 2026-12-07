/*
 * CcpCommand (game/commands/imp/ccp/ccp_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/ccp/ccp_command.h"
#include "game/god/god.h"

void CcpCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CCP);
}

const char *CcpCommand::args() const
{
    return "<char>";
}

const char *CcpCommand::summary() const
{
    return "toggle the CCP flag";
}

const char *CcpCommand::detail() const
{
    return "Toggles the flag that marks an imp's own body while usurping. For repairs only.";
}
