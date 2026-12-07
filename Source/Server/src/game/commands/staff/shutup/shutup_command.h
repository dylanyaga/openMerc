/*
 * ShutupCommand (game/commands/chat_command.h): #shutup.
 */
#ifndef OPENMERC_COMMANDS_STAFF_SHUTUP_SHUTUP_COMMAND_H
#define OPENMERC_COMMANDS_STAFF_SHUTUP_SHUTUP_COMMAND_H

#include "game/commands/staff/staff_command.h"

class ShutupCommand final : public StaffCommand {
  public:
    const char *name() const override
    {
        return "shutup";
    }
    Who who() const override
    {
        return Who::god_imp_usurp_staff;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
