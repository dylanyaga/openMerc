/*
 * SpellignoreCommand (game/commands/chat_command.h): #spellignore.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_SPELLIGNORE_SPELLIGNORE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_SPELLIGNORE_SPELLIGNORE_COMMAND_H

#include "game/commands/player/player_command.h"

class SpellignoreCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "spellignore";
    }
    Who who() const override
    {
        return Who::any_player;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
