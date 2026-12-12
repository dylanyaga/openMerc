/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The shared steps of the # commands (game/commands/command_steps.h).
 */
#include "core/server.h"
#include "game/commands/command_steps.h"
#include "app/game_log.h"
#include "core/helper.h"

void BankTransfer::run(Character cn, int g, int s) const
{
    int m, v;

    m = XY2M(cn->x, cn->y);
    if (!(Tile(m)->flags & MF_BANK)) {
        cn.log(0, "%s", where_text);
        return;
    }
    v = 100 * g + s;
    // DB: very large numbers map to negative signed integers - so this might be confusing as well
    if (v < 0) {
        cn.log(0, "%s", negative_text);
        return;
    }
    if (v > available(cn)) {
        cn.log(0, "%s", short_text);
        return;
    }
    move(cn, v);

    cn.update();

    cn.log(1, "You %s %dG %dS; your new balance is %dG %dS.\n", verb, v / 100, v % 100, cn->data[CHD_BANK] / 100,
           cn->data[CHD_BANK] % 100);
}

void do_emote(Character cn, char *text)
{
    if (!text) {
        return;
    }

    if (strchr(text, '%')) {
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You feel guilty.\n");
        chlog(cn.nr(), "emote: feels guilty (%s)", text);
    } else if (cn.is_invisible()) // JC: 091200: added anonymous emote
    {
        game().map.area_emote(cn, cn->x, cn->y, 2, ("Somebody " + std::string(text) + ".\n").c_str());
        chlog(cn.nr(), "emote(inv): %s", text);

    } else {
        game().map.area_emote(cn, cn->x, cn->y, 2, (std::string(cn->name) + " " + text + ".\n").c_str());
        chlog(cn.nr(), "emote: %s", text);
    }
}

void do_ignore(Character cn, char *name, int flag)
{
    int n, co, tmp;

    if (!flag) {
        tmp = CHD_IGNORE1ST;
    } else {
        tmp = CHD_HARDIGNORE1ST;
    }

    if (name[0] == 0) {
        cn.log(1, "Your ignore group consists of:\n");
        for (n = tmp; n < tmp + 10; n++) {
            if ((co = cn->data[n]) == 0) {
                continue;
            }
            cn.log(1, "%15.15s\n", Character(co)->name);
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            cn.log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn.nr()) {
            cn.log(0, "Ignoring yourself won't do you much good.\n");
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (cn->data[n] == co) {
                cn->data[n] = 0;
                cn.log(1, "%s removed from your ignore group.\n", Character(co)->name);
                return;
            }
        }
        if (!Character(co).is_player()) {
            cn.log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (cn->data[n] == 0) {
                cn->data[n] = co;
                cn.log(1, "%s added to your ignore group.\n", Character(co)->name);
                return;
            }
        }
        cn.log(0, "Sorry, I can only handle ten ignore group members.\n");
    }
}

void do_list_all_flagged(Character cn, unsigned long long flag)
{
    for (Character co : Character::all()) {
        if (!co.is_player() || !co.has(flag)) {
            continue;
        }
        cn.log(1, "%04d %s\n", co.nr(), co->name);
    }
}

void HearingToggle::toggle(Character cn) const
{
    cn->flags ^= flag;

    if (cn.has(flag)) {
        cn.log(1, "%s", on_text);
    } else {
        cn.log(1, "%s", off_text);
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Set %s to %s", name, cn.has(flag) ? "on" : "off");
    }
}
