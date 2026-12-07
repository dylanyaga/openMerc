/*
 * HelpCommand (game/commands/chat_command.h): #help.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_HELP_HELP_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_HELP_HELP_COMMAND_H

#include "game/commands/player/player_command.h"

class HelpCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "help";
    }
    Who who() const override
    {
        return Who::anyone;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
