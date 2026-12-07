/*
 * ListblackCommand (game/commands/chat_command.h): #listblack.
 */
#ifndef OPENMERC_COMMANDS_IMP_LISTBLACK_LISTBLACK_COMMAND_H
#define OPENMERC_COMMANDS_IMP_LISTBLACK_LISTBLACK_COMMAND_H

#include "game/commands/imp/imp_command.h"

class ListblackCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "listblack";
    }
    Who who() const override
    {
        return Who::god_imp_usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
