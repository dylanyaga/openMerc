/*
 * LookinvCommand (game/commands/chat_command.h): #lookinv.
 */
#ifndef OPENMERC_COMMANDS_GREATER_GOD_LOOKINV_LOOKINV_COMMAND_H
#define OPENMERC_COMMANDS_GREATER_GOD_LOOKINV_LOOKINV_COMMAND_H

#include "game/commands/greater_god/greater_god_command.h"

class LookinvCommand final : public GreaterGodCommand {
  public:
    const char *name() const override
    {
        return "lookinv";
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
