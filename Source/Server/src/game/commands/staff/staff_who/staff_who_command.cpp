/*
 * StaffWhoCommand (game/commands/staff/staff_who/staff_who_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/staff_who/staff_who_command.h"
#include "game/god/god.h"

void StaffWhoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_who(Character(cn));
}

const char *StaffWhoCommand::summary() const
{
    return "players, with numbers";
}

const char *StaffWhoCommand::detail() const
{
    return "Lists the players online with their character numbers, experience and area. Imps and gods also see "
           "hidden players, usurped NPCs and invisible characters below their level.";
}
