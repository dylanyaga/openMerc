/*
 * EnterCommand (game/commands/imp/enter/enter_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/enter/enter_command.h"

namespace {

void do_enter(Character cn)
{
    cn->flags &= ~(CF_NOWHO | CF_INVISIBLE);
    game().announcer.announce(cn, Character(), "%s entered the game.\n", cn->name);
}

} // namespace

void EnterCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_enter(Character(cn));
}

const char *EnterCommand::summary() const
{
    return "fake entering the game";
}

const char *EnterCommand::detail() const
{
    return "Makes you visible and listed again, and everyone is told you entered.";
}
