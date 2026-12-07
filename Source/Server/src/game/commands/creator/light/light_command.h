/*
 * LightCommand (game/commands/chat_command.h): #light.
 */
#ifndef OPENMERC_COMMANDS_CREATOR_LIGHT_LIGHT_COMMAND_H
#define OPENMERC_COMMANDS_CREATOR_LIGHT_LIGHT_COMMAND_H

#include "game/commands/creator/creator_command.h"

class LightCommand final : public CreatorCommand {
  public:
    const char *name() const override
    {
        return "light";
    }
    Who who() const override
    {
        return Who::creator;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
