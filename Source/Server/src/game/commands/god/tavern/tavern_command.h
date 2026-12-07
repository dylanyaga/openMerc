/*
 * TavernCommand (game/commands/chat_command.h): #tavern.
 */
#ifndef OPENMERC_COMMANDS_GOD_TAVERN_TAVERN_COMMAND_H
#define OPENMERC_COMMANDS_GOD_TAVERN_TAVERN_COMMAND_H

#include "game/commands/god/god_command.h"

class TavernCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "tavern";
    }
    Who who() const override
    {
        return Who::god_player;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
