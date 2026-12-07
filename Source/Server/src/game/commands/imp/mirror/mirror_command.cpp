/*
 * MirrorCommand (game/commands/imp/mirror/mirror_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/mirror/mirror_command.h"
#include "game/god/god.h"

void MirrorCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_mirror(Character(cn), arg[1], arg[2]);
}

const char *MirrorCommand::args() const
{
    return "<player> [<bonus>]";
}

const char *MirrorCommand::summary() const
{
    return "hostile copy";
}

const char *MirrorCommand::detail() const
{
    return "Makes a copy of the player beside you that attacks them: their attributes and skills, bare-handed with "
           "their weapon skill plus the bonus, and your weapon and armour values.";
}
