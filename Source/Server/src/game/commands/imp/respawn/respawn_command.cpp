/*
 * RespawnCommand (game/commands/imp/respawn/respawn_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/respawn/respawn_command.h"

namespace {

void do_respawn(Character cn, Character co)
{
    if (co.nr() < 1 || co.nr() >= MAXTCHARS) {
        cn.log(0, "That template number is a bit strange, don't you think so, dude?\n");
        return;
    }
    globals()->reset_char = co.nr();
}

} // namespace

void RespawnCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_respawn(Character(cn), Character(atoi(arg[1])));
}

const char *RespawnCommand::args() const
{
    return "<template>";
}

const char *RespawnCommand::summary() const
{
    return "respawn an NPC now";
}

const char *RespawnCommand::detail() const
{
    return "The NPCs of that character template (#npclist shows the numbers) respawn at once.";
}
