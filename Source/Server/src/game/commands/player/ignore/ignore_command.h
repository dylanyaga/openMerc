/*
 * IgnoreCommand (game/commands/chat_command.h): #ignore.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_IGNORE_IGNORE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_IGNORE_IGNORE_COMMAND_H

#include "game/commands/player/player_command.h"

class IgnoreCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "ignore";
    }
    Who who() const override
    {
        return Who::any_player;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
