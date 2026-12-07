/*
 * DepositCommand (game/commands/player/deposit/deposit_command.h).
 */
#include "core/server.h"
#include "game/commands/player/deposit/deposit_command.h"
#include "game/commands/command_steps.h"

namespace {

class Deposit final : public BankTransfer {
    const char *where_text() const override
    {
        return "Sorry, deposit works only in banks.\n";
    }
    const char *negative_text() const override
    {
        return "If you want to withdraw money, then say so!\n";
    }
    const char *short_text() const override
    {
        return "Sorry, you don't have that much money.\n";
    }
    const char *verb() const override
    {
        return "deposited";
    }
    int available(Character cn) const override
    {
        return cn->gold;
    }
    void move(Character cn, int v) const override
    {
        cn->gold -= v;
        cn->data[CHD_BANK] += v;
    }
};

} // namespace

void DepositCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    Deposit().run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

const char *DepositCommand::args() const
{
    return "<gold> [<silver>]";
}

const char *DepositCommand::summary() const
{
    return "money into the bank";
}

const char *DepositCommand::detail() const
{
    return "In a bank: moves that much money from your purse into your account.";
}
