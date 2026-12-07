/*
 * StaffWhoCommand (game/commands/chat_command.h): #who.
 */
#ifndef OPENMERC_COMMANDS_STAFF_STAFF_WHO_STAFF_WHO_COMMAND_H
#define OPENMERC_COMMANDS_STAFF_STAFF_WHO_STAFF_WHO_COMMAND_H

#include "game/commands/staff/staff_command.h"

class StaffWhoCommand final : public StaffCommand {
  public:
    const char *name() const override
    {
        return "who";
    }
    Who who() const override
    {
        return Who::god_imp_usurp_staff;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
