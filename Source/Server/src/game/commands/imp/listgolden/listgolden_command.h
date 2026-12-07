/*
 * ListgoldenCommand (game/commands/chat_command.h): #listgolden.
 */
#ifndef OPENMERC_COMMANDS_IMP_LISTGOLDEN_LISTGOLDEN_COMMAND_H
#define OPENMERC_COMMANDS_IMP_LISTGOLDEN_LISTGOLDEN_COMMAND_H

#include "game/commands/imp/imp_command.h"

class ListgoldenCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "listgolden";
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
