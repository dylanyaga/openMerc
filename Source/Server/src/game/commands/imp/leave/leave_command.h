/*
 * LeaveCommand (game/commands/chat_command.h): #leave.
 */
#ifndef OPENMERC_COMMANDS_IMP_LEAVE_LEAVE_COMMAND_H
#define OPENMERC_COMMANDS_IMP_LEAVE_LEAVE_COMMAND_H

#include "game/commands/imp/imp_command.h"

class LeaveCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "leave";
    }
    Who who() const override
    {
        return Who::god_imp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
