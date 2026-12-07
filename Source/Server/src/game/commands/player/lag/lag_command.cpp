/*
 * LagCommand (game/commands/player/lag/lag_command.h).
 */
#include "core/server.h"
#include "game/commands/player/lag/lag_command.h"

namespace {

void do_lag(Character cn, int lag)
{
    if (lag == 0) {
        cn.log(1, "Lag control turned off (was at %d).\n", cn->data[CHD_LAG] / TICKS);
        cn->data[CHD_LAG] = 0;
        return;
    }
    if (lag > 20 || lag < 3) {
        cn.log(1, "Lag control needs a value between 3 and 20. Use 0 to turn it off.\n");
        return;
    }
    cn->data[CHD_LAG] = lag * TICKS;
    cn.log(1, "Lag control will turn you to stone if lag exceeds %d seconds.\n", lag);
}

} // namespace

void LagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_lag(Character(cn), atoi(arg[1]));
}

const char *LagCommand::args() const
{
    return "<seconds>";
}

const char *LagCommand::summary() const
{
    return "turn to stone when lagging";
}

const char *LagCommand::detail() const
{
    return "When your connection lags more than that many seconds (3 to 20), your character turns to stone until it "
           "catches up, and nothing can attack it meanwhile. #lag 0 turns it off.";
}
