/*
 * ListbanCommand (game/commands/chat_command.h): #listban.
 */
#ifndef OPENMERC_COMMANDS_IMP_LISTBAN_LISTBAN_COMMAND_H
#define OPENMERC_COMMANDS_IMP_LISTBAN_LISTBAN_COMMAND_H

#include "game/commands/imp/imp_command.h"

class ListbanCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "listban";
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
