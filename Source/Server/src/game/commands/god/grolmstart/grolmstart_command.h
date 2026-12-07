/*
 * GrolmstartCommand (game/commands/chat_command.h): #grolmstart.
 */
#ifndef OPENMERC_COMMANDS_GOD_GROLMSTART_GROLMSTART_COMMAND_H
#define OPENMERC_COMMANDS_GOD_GROLMSTART_GROLMSTART_COMMAND_H

#include "game/commands/god/god_command.h"

class GrolmstartCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "grolmstart";
    }
    Who who() const override
    {
        return Who::god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
