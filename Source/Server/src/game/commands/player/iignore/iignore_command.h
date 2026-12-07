/*
 * IignoreCommand (game/commands/chat_command.h): #iignore.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_IIGNORE_IIGNORE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_IIGNORE_IIGNORE_COMMAND_H

#include "game/commands/player/player_command.h"

class IignoreCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "iignore";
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
