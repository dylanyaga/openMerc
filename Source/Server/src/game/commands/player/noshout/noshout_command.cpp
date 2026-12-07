/*
 * NoshoutCommand (game/commands/player/noshout/noshout_command.h).
 */
#include "core/server.h"
#include "game/commands/player/noshout/noshout_command.h"
#include "game/commands/command_steps.h"

namespace {

class NoShout final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOSHOUT;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people #shout.\n";
    }
    const char *off_text() const override
    {
        return "You will hear people #shout.\n";
    }
    const char *name() const override
    {
        return "noshout";
    }
};

} // namespace

void NoshoutCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    NoShout().toggle(Character(cn));
}

const char *NoshoutCommand::summary() const
{
    return "toggle hearing shouts";
}

const char *NoshoutCommand::detail() const
{
    return "Switches hearing other players' #shout off or on.";
}
