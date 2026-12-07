/*
 * PohLeaderCommand (game/commands/poh_leader/poh_leader_command.h).
 */
#include "game/commands/poh_leader/poh_leader_command.h"

namespace {

constexpr HelpSection poh_leader_section(1, "Purple of Honour leader:", 1);

} // namespace

const HelpSection *PohLeaderCommand::section() const
{
    return &poh_leader_section;
}
