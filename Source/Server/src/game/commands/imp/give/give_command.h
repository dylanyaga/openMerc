/*
 * GiveCommand (game/commands/chat_command.h): #give.
 */
#ifndef OPENMERC_COMMANDS_IMP_GIVE_GIVE_COMMAND_H
#define OPENMERC_COMMANDS_IMP_GIVE_GIVE_COMMAND_H

#include "game/commands/imp/imp_command.h"

class GiveCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "give";
    }
    Who who() const override
    {
        return Who::god_imp_usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
