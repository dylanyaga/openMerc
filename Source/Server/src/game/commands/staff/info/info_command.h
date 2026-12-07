/*
 * InfoCommand (game/commands/chat_command.h): #info.
 */
#ifndef OPENMERC_COMMANDS_STAFF_INFO_INFO_COMMAND_H
#define OPENMERC_COMMANDS_STAFF_INFO_INFO_COMMAND_H

#include "game/commands/staff/staff_command.h"

class InfoCommand final : public StaffCommand {
  public:
    const char *name() const override
    {
        return "info";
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
