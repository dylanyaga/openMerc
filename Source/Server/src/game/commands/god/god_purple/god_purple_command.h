/*
 * GodPurpleCommand (game/commands/chat_command.h): #purple.
 */
#ifndef OPENMERC_COMMANDS_GOD_GOD_PURPLE_GOD_PURPLE_COMMAND_H
#define OPENMERC_COMMANDS_GOD_GOD_PURPLE_GOD_PURPLE_COMMAND_H

#include "game/commands/god/god_command.h"

class GodPurpleCommand final : public GodCommand {
  public:
    const char *name() const override
    {
        return "purple";
    }
    Who who() const override
    {
        return Who::god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
