/*
 * WithdrawCommand (game/commands/player/withdraw/withdraw_command.h).
 */
#include "core/server.h"
#include "game/commands/player/withdraw/withdraw_command.h"
#include "game/commands/command_steps.h"

namespace {

class Withdraw final : public BankTransfer {
    const char *where_text() const override
    {
        return "Sorry, withdraw works only in banks.\n";
    }
    const char *negative_text() const override
    {
        return "If you want to deposit money, then say so!\n";
    }
    const char *short_text() const override
    {
        return "Sorry, you don't have that much money in the bank.\n";
    }
    const char *verb() const override
    {
        return "withdraw";
    }
    int available(Character cn) const override
    {
        return cn->data[CHD_BANK];
    }
    void move(Character cn, int v) const override
    {
        cn->gold += v;
        cn->data[CHD_BANK] -= v;
    }
};

} // namespace

void WithdrawCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    Withdraw().run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

const char *WithdrawCommand::args() const
{
    return "<gold> [<silver>]";
}

const char *WithdrawCommand::summary() const
{
    return "money from the bank";
}

const char *WithdrawCommand::detail() const
{
    return "In a bank: moves that much money from your account into your purse.";
}
