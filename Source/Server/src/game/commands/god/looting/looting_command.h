/*
 * LootingCommand (game/commands/chat_command.h): #looting.
 */
#ifndef OPENMERC_COMMANDS_GOD_LOOTING_LOOTING_COMMAND_H
#define OPENMERC_COMMANDS_GOD_LOOTING_LOOTING_COMMAND_H

#include "game/commands/god/god_command.h"

class LootingCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "looting";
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
