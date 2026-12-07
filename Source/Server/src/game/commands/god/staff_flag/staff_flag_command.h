/*
 * StaffFlagCommand (game/commands/chat_command.h): #staff.
 */
#ifndef OPENMERC_COMMANDS_GOD_STAFF_FLAG_STAFF_FLAG_COMMAND_H
#define OPENMERC_COMMANDS_GOD_STAFF_FLAG_STAFF_FLAG_COMMAND_H

#include "game/commands/god/god_command.h"

class StaffFlagCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "staff";
    }
    Who who() const override
    {
        return Who::god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
