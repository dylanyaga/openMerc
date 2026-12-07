/*
 * BalanceCommand (game/commands/player/balance/balance_command.h).
 */
#include "core/server.h"
#include "game/commands/player/balance/balance_command.h"
#include "game/depot.h"

namespace {

void do_balance(Character cn)
{
    int m, tmp;

    m = XY2M(cn->x, cn->y);
    if (!(Tile(m)->flags & MF_BANK)) {
        cn.log(0, "Sorry, balance works only in banks.\n");
        return;
    }
    cn.log(1, "Your balance is %dG %dS.\n", cn->data[CHD_BANK] / 100, cn->data[CHD_BANK] % 100);

    tmp = Depot(cn).rent();

    if (tmp) {
        cn.log(1, "The rent for your depot is %dG %dS per Astonian day or %dG %dS per Earth day.\n", tmp / 100,
               tmp % 100, (tmp * 18) / 100, (tmp * 18) % 100);
    }

    if (cn->depot_sold) {
        cn.log(1, "The bank sold %d items from your depot to cover the costs.\n", cn->depot_sold);
        cn->depot_sold = 0;
    }

    if (cn->depot_cost) {
        cn.log(1, "%dG %dS were deducted from your bank account as rent for your depot.\n", cn->depot_cost / 100,
               cn->depot_cost % 100);
        cn->depot_cost = 0;
    }
}

} // namespace

void BalanceCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_balance(Character(cn));
}

const char *BalanceCommand::summary() const
{
    return "bank balance and rent";
}

const char *BalanceCommand::detail() const
{
    return "In a bank: your account's balance, your depot's rent, and what the bank sold or charged for the rent since "
           "you last asked.";
}
