/*
 * FightbackCommand (game/commands/player/fightback/fightback_command.h).
 */
#include "core/server.h"
#include "game/commands/player/fightback/fightback_command.h"

namespace {

void do_fightback(Character cn)
{
    if (cn->data[CHD_FIGHTBACK]) {
        cn->data[CHD_FIGHTBACK] = 0;
        cn.log(1, "Auto-Fightback enabled.\n");
    } else {
        cn->data[CHD_FIGHTBACK] = 1;
        cn.log(1, "Auto-Fightback disabled.\n");
    }
}

} // namespace

void FightbackCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_fightback(Character(cn));
}

const char *FightbackCommand::summary() const
{
    return "toggle fighting back";
}

const char *FightbackCommand::detail() const
{
    return "Switches automatic fighting back on or off: when on (the start), you strike back at whoever attacks you.";
}
