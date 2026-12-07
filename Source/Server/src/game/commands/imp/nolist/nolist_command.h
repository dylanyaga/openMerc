/*
 * NolistCommand (game/commands/chat_command.h): #nolist.
 */
#ifndef OPENMERC_COMMANDS_IMP_NOLIST_NOLIST_COMMAND_H
#define OPENMERC_COMMANDS_IMP_NOLIST_NOLIST_COMMAND_H

#include "game/commands/imp/imp_command.h"

class NolistCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "nolist";
    }
    Who who() const override
    {
        return Who::god_imp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
