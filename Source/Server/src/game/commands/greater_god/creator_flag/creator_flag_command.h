/*
 * CreatorFlagCommand (game/commands/chat_command.h): #creator.
 */
#ifndef OPENMERC_COMMANDS_GREATER_GOD_CREATOR_FLAG_CREATOR_FLAG_COMMAND_H
#define OPENMERC_COMMANDS_GREATER_GOD_CREATOR_FLAG_CREATOR_FLAG_COMMAND_H

#include "game/commands/greater_god/greater_god_command.h"

class CreatorFlagCommand final : public GreaterGodCommand {
  public:
    const char *name() const override
    {
        return "creator";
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
