/*
 * BuildCommand (game/commands/chat_command.h): #build.
 */
#ifndef OPENMERC_COMMANDS_CREATOR_BUILD_BUILD_COMMAND_H
#define OPENMERC_COMMANDS_CREATOR_BUILD_BUILD_COMMAND_H

#include "game/commands/creator/creator_command.h"

class BuildCommand final : public CreatorCommand {
  public:
    const char *name() const override
    {
        return "build";
    }
    Who who() const override
    {
        return Who::creator;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
