/*
 * LuckCommand (game/commands/chat_command.h): #luck.
 */
#ifndef OPENMERC_COMMANDS_IMP_LUCK_LUCK_COMMAND_H
#define OPENMERC_COMMANDS_IMP_LUCK_LUCK_COMMAND_H

#include "game/commands/imp/imp_command.h"

class LuckCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "luck";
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
