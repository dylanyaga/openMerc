/*
 * PlayerPurpleCommand (game/commands/player/player_purple/player_purple_command.h).
 */
#include "core/server.h"
#include "game/commands/player/player_purple/player_purple_command.h"
#include "game/effects/effect_kind.h"
#include "app/game_log.h"

namespace {

void do_become_purple(Character cn)
{
    if (globals()->ticker - cn->data[CHD_PURPLEASKED] < minutes(1) && !(cn->kindred & KIN_PURPLE)) {
        cn.log(0, " \n");
        cn.log(0, "You feel a god leave you. You feel alone. Scared. Unprotected.\n");
        cn.log(0, " \n");
        cn.log(0, "Another presence enters your mind. You feel hate. Lust. Rage. A Purple Cloud engulfs you.\n");
        cn.log(0, " \n");
        cn.log(0, "\"THE GOD OF THE PURPLE WELCOMES YOU, MORTAL! MAY YOU BE A GOOD SLAVE!\"\n");
        cn.log(0, " \n");
        cn.log(2, "Player killing flag set. May you enjoy the killing.\n");
        cn.log(0, " \n");
        cn->kindred |= KIN_PURPLE;
        cn->temple_x = 558;
        cn->temple_y = 542;

        cn.update();

        chlog(cn.nr(), "Converted to purple.");

        cn.show_effect(FX_EVILMAGIC);
    } else {
        cn.log(0, "Hmm. Nothing happened.\n");
    }
}

} // namespace

void PlayerPurpleCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_become_purple(Character(cn));
}

const char *PlayerPurpleCommand::summary() const
{
    return "join the Purple One";
}

const char *PlayerPurpleCommand::detail() const
{
    return "Works only right after a priest of the Purple One offers it: you become a player killer, who may attack "
           "and be attacked by other purple players. #skua leaves again.";
}
