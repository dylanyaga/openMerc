/*
 * PolCommand (game/commands/chat_command.h): #pol.
 */
#ifndef OPENMERC_COMMANDS_POH_LEADER_POL_POL_COMMAND_H
#define OPENMERC_COMMANDS_POH_LEADER_POL_POL_COMMAND_H

#include "game/commands/poh_leader/poh_leader_command.h"

class PolCommand final : public PohLeaderCommand {
  public:
    const char *name() const override
    {
        return "pol";
    }
    Who who() const override
    {
        return Who::poh_leader;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
