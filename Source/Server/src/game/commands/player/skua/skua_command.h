/*
 * SkuaCommand (game/commands/chat_command.h): #skua.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_SKUA_SKUA_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_SKUA_SKUA_COMMAND_H

#include "game/commands/player/player_command.h"

class SkuaCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "skua";
    }
    Who who() const override
    {
        return Who::anyone;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
