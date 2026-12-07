/*
 * ExitCommand (game/commands/chat_command.h): #exit.
 */
#ifndef OPENMERC_COMMANDS_IMP_EXIT_EXIT_COMMAND_H
#define OPENMERC_COMMANDS_IMP_EXIT_EXIT_COMMAND_H

#include "game/commands/imp/imp_command.h"

class ExitCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "exit";
    }
    Who who() const override
    {
        return Who::usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
