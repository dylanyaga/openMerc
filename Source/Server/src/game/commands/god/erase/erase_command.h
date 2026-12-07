/*
 * EraseCommand (game/commands/chat_command.h): #erase.
 */
#ifndef OPENMERC_COMMANDS_GOD_ERASE_ERASE_COMMAND_H
#define OPENMERC_COMMANDS_GOD_ERASE_ERASE_COMMAND_H

#include "game/commands/god/god_command.h"

class EraseCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "erase";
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
