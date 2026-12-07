/*
 * StaffFlagCommand (game/commands/god/staff_flag/staff_flag_command.h).
 */
#include "core/server.h"
#include "game/commands/god/staff_flag/staff_flag_command.h"
#include "game/god/god.h"

void StaffFlagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_STAFF);
}

const char *StaffFlagCommand::args() const
{
    return "<player>";
}

const char *StaffFlagCommand::summary() const
{
    return "toggle staff rights";
}

const char *StaffFlagCommand::detail() const
{
    return "Makes the player a staff member, or no longer one.";
}
