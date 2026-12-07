/*
 * SkuaCommand (game/commands/player/skua/skua_command.h).
 */
#include "core/server.h"
#include "game/commands/player/skua/skua_command.h"
#include "game/effects/effect_kind.h"
#include "app/game_log.h"

namespace {

void do_become_skua(Character cn)
{
    int days;

    if (!(cn->kindred & KIN_PURPLE)) {
        cn.log(0, "Hmm. Nothing happened.\n");
        return;
    } else {
        days = (globals()->ticker - cn->data[CHD_ATTACKTIME]) / minutes(1) / 60 / 24;
        if (days < 30) {
            cn.log(0, "You have %u days of penance left.\n", 30 - days);
            return;
        }

        cn.log(0, " \n");
        cn.log(0, "You feel the presence of a god again. You feel protected.  Your desire to kill subsides.\n");
        cn.log(0, " \n");
        cn.log(0, "\"THE GOD SKUA WELCOMES YOU, MORTAL! YOUR BONDS OF SLAVERY ARE BROKEN!\"\n");
        cn.log(0, " \n");
        cn.log(2, "Player killing flag cleared.\n");
        cn.log(0, " \n");

        cn->kindred &= ~KIN_PURPLE;
        cn->data[CHD_ATTACKTIME] = 0;
        cn->data[CHD_ATTACKVICT] = 0;
        cn->temple_x = 512;
        cn->temple_y = 512;
        chlog(cn.nr(), "Converted to skua. (%u days elapsed)", days);
        cn.show_effect(FX_EVILMAGIC);
    }
}

} // namespace

void SkuaCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_become_skua(Character(cn));
}

const char *SkuaCommand::summary() const
{
    return "leave the Purple One";
}

const char *SkuaCommand::detail() const
{
    return "Brings a purple player back to Skua, after 30 days without attacking a player (it says how many are "
           "left).";
}
