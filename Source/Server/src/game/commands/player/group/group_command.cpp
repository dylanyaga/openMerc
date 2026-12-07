/*
 * GroupCommand (game/commands/player/group/group_command.h).
 */
#include "core/server.h"
#include "game/commands/player/group/group_command.h"

namespace {

void do_group(Character cn, char *name)
{
    int n, co, tmp, allow;

    if (name[0] == 0) {
        cn.log(1, "Your group consists of:\n");
        cn.log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", cn->name, from_milli(cn->a_hp), cn->hp[ST_TOTAL],
               from_milli(cn->a_end), cn->end[ST_TOTAL], from_milli(cn->a_mana), cn->mana[ST_TOTAL]);
        for (n = 1; n < 10; n++) {
            if ((co = cn->data[n]) == 0) {
                continue;
            }
            if (Character(co).has_in_group(cn)) {
                cn.log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", Character(co)->name, from_milli(Character(co)->a_hp),
                       Character(co)->hp[ST_TOTAL], from_milli(Character(co)->a_end), Character(co)->end[ST_TOTAL],
                       from_milli(Character(co)->a_mana), Character(co)->mana[ST_TOTAL]);
            } else {
                cn.log(1, "%-15.15s (not acknowledged)\n", Character(co)->name);
            }
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            cn.log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn.nr()) {
            cn.log(0, "You're automatically part of your own group.\n");
            return;
        }
        if (!Character(co).is_player()) {
            cn.log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        if (Character(co)->used != USE_ACTIVE ||
            (Character(co).is_invisible() && (cn.invis_level() < Character(co).invis_level()))) {
            cn.log(0, "Sorry, %s seems not to be online.\n", name);
            for (n = 1; n < 10; n++) {
                if (cn->data[n] == co) {
                    cn.log(0, "Inactive player removed from your group.\n");
                    cn->data[n] = 0;
                }
            }
            return;
        }
        for (n = 1; n < 10; n++) {
            if (cn->data[n] == co) {
                cn->data[n] = 0;
                cn.log(1, "%s removed from your group.\n", Character(co)->name);
                Character(co).log(0, "You are no longer part of %s's group.\n", cn->name);
                return;
            }
        }

        switch (max(cn.rank(), Character(co).rank())) {
        case 21:
            allow = 4;
            break;
        case 22:
            allow = 5;
            break;
        case 23:
            allow = 6;
            break;
        default:
            allow = 3;
            break;
        }

        if (abs(tmp = cn.rank_diff(Character(co))) > allow) {
            cn.log(0, "Sorry, you cannot group with %s; he is %d ranks %s you. Maximum distance is %d.\n",
                   Character(co)->name, abs(tmp), tmp > 0 ? "above" : "below", allow);
            return;
        }

        for (n = 1; n < 10; n++) {
            if (cn->data[n] == 0) {
                cn->data[n] = co;
                cn.log(1, "%s added to your group.\n", Character(co)->name);
                Character(co).log(0, "You are now part of %s's group.\n", cn->name);

                if (Character(co).has_in_group(cn)) {
                    cn.log(1, "Two way group established.\n");
                    Character(co).log(1, "Two way group established.\n");
                } else {
                    Character(co).log(0, "Use \"#group %s\" to add her/him to your group.\n", cn->name);
                }
                return;
            }
        }
        cn.log(0, "Sorry, I can only handle ten group members.\n");
    }
}

} // namespace

void GroupCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_group(Character(cn), arg[1]);
}

const char *GroupCommand::args() const
{
    return "[<player>]";
}

const char *GroupCommand::summary() const
{
    return "group with a player";
}

const char *GroupCommand::detail() const
{
    return "Adds the player to your group, or removes them. The group works once both have added each other; up to 9 "
           "others, at most 3 ranks apart (more at the highest ranks). #group alone lists your group with hit points, "
           "endurance and mana.";
}
