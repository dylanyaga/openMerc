/*
 * PohCommand (game/commands/chat_command.h): #poh.
 */
#ifndef OPENMERC_COMMANDS_POH_LEADER_POH_POH_COMMAND_H
#define OPENMERC_COMMANDS_POH_LEADER_POH_POH_COMMAND_H

#include "game/commands/poh_leader/poh_leader_command.h"

class PohCommand final : public PohLeaderCommand {
  public:
    const char *name() const override
    {
        return "poh";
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
