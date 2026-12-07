/*
 * SoulstoneCommand (game/commands/chat_command.h): #soulstone.
 */
#ifndef OPENMERC_COMMANDS_GOD_SOULSTONE_SOULSTONE_COMMAND_H
#define OPENMERC_COMMANDS_GOD_SOULSTONE_SOULSTONE_COMMAND_H

#include "game/commands/god/god_command.h"

class SoulstoneCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "soulstone";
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
