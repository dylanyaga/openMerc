/*
 * DepotCommand (game/commands/player/depot/depot_command.h).
 */
#include "core/server.h"
#include "game/commands/player/depot/depot_command.h"
#include "game/depot.h"

namespace {

void do_depot(Character cn)
{
    cn.log(1,
           "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    Depot(cn).show(cn);
}

} // namespace

void DepotCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_depot(Character(cn));
}

const char *DepotCommand::summary() const
{
    return "open your bank depot";
}

const char *DepotCommand::detail() const
{
    return "In a bank: opens your depot, where you can store up to 62 items for a rent per item.";
}
