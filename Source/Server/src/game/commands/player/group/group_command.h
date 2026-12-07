/*
 * GroupCommand (game/commands/chat_command.h): #group.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_GROUP_GROUP_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_GROUP_GROUP_COMMAND_H

#include "game/commands/player/player_command.h"

class GroupCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "group";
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
