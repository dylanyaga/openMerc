/*
 * GreatergodFlagCommand (game/commands/chat_command.h): #greatergod.
 */
#ifndef OPENMERC_COMMANDS_GREATER_GOD_GREATERGOD_FLAG_GREATERGOD_FLAG_COMMAND_H
#define OPENMERC_COMMANDS_GREATER_GOD_GREATERGOD_FLAG_GREATERGOD_FLAG_COMMAND_H

#include "game/commands/greater_god/greater_god_command.h"

class GreatergodFlagCommand final : public GreaterGodCommand {
  public:
    const char *name() const override
    {
        return "greatergod";
    }
    Who who() const override
    {
        return Who::greater_god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
