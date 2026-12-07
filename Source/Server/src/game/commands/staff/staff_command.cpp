/*
 * StaffCommand (game/commands/staff/staff_command.h).
 */
#include "game/commands/staff/staff_command.h"

namespace {

constexpr HelpSection staff_section(2, "Staff:", 2);

} // namespace

const HelpSection *StaffCommand::section() const
{
    return &staff_section;
}
