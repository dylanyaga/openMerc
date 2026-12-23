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
 * The # commands #help lists for this section: everyone's commands (game/commands/chat_command.h).
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "app/game_log.h"
#include "game/commands/command_steps.h"
#include "game/characters/depot.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"

namespace {

void do_allow(Character cn, Character co)
{
    cn->player.allowed_looter = co.nr();
    if (co) {
        cn.log(0, "%s is now allowed to access your grave.\n", co->name);
    } else {
        cn.log(0, "Nobody may now access your grave.\n");
    }
}

void do_balance(Character cn)
{
    int m, tmp;

    m = XY2M(cn->x, cn->y);
    if (!(Tile(m)->flags & MF_BANK)) {
        cn.log(0, "Sorry, balance works only in banks.\n");
        return;
    }
    cn.log(1, "Your balance is %dG %dS.\n", cn->player.bank / 100, cn->player.bank % 100);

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

int deposit_transfer_available(Character cn)
{
    return cn->gold;
}

void deposit_transfer_move(Character cn, int v)
{
    cn->gold -= v;
    cn->player.bank += v;
}

constexpr BankTransfer deposit_transfer{
        .where_text = "Sorry, deposit works only in banks.\n",
        .negative_text = "If you want to withdraw money, then say so!\n",
        .short_text = "Sorry, you don't have that much money.\n",
        .verb = "deposited",
        .available = deposit_transfer_available,
        .move = deposit_transfer_move,
};

void do_depot(Character cn)
{
    cn.log(1,
           "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    Depot(cn).show(cn);
}

void do_fightback(Character cn)
{
    if (cn->player.dont_fight_back) {
        cn->player.dont_fight_back = 0;
        cn.log(1, "Auto-Fightback enabled.\n");
    } else {
        cn->player.dont_fight_back = 1;
        cn.log(1, "Auto-Fightback disabled.\n");
    }
}

void do_follow(Character cn, char *name)
{
    int co;

    if (name[0] == 0) {
        if ((co = cn->any.following) != 0) {
            cn.log(1, "You're following %s; type '#follow self' to stop.\n", Character(co)->name);
        } else {
            cn.log(1, "You're not following anyone.\n");
        }
        return;
    }
    co = cn.find_named(name).nr();
    if (!co) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    if (co == cn.nr()) {
        cn.log(1, "Now following no one.\n");
        cn->any.following = 0;
        cn->goto_x = 0;
        return;
    }
    /* CS, 991127: No #FOLLOW of invisible Imps */
    if (Character(co).has(CF_INVISIBLE | CF_NOWHO) && Character(co).invis_level() > cn.invis_level()) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    cn->any.following = co;
    cn.log(1, "Now following %s.\n", Character(co)->name);
}

void do_gold(Character cn, int val)
{
    if (!cn.hand().empty()) {
        cn.log(0, "Please remove the item from your mouse cursor first.\n");
        return;
    }
    if (val < 1) {
        cn.log(0, "That's not very much, is it?\n");
        return;
    }
    val *= 100;
    if (val > cn->gold || val < 0) {
        cn.log(0, "You don't have that much gold!\n");
        return;
    }

    cn->gold -= val;
    cn.hand().hold_money(val);

    cn.update();

    cn.log(1, "You take %dG from your purse.\n", val / 100);
}

void do_group(Character cn, char *name)
{
    int n, co, tmp, allow;

    if (name[0] == 0) {
        cn.log(1, "Your group consists of:\n");
        cn.log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", cn->name, from_milli(cn->a_hp), cn->hp[ST_TOTAL],
               from_milli(cn->a_end), cn->end[ST_TOTAL], from_milli(cn->a_mana), cn->mana[ST_TOTAL]);
        for (n = 0; n < GROUP_MEMBERS; n++) {
            if ((co = cn->player.group_members[n]) == 0) {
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
            for (n = 0; n < GROUP_MEMBERS; n++) {
                if (cn->player.group_members[n] == co) {
                    cn.log(0, "Inactive player removed from your group.\n");
                    cn->player.group_members[n] = 0;
                }
            }
            return;
        }
        for (n = 0; n < GROUP_MEMBERS; n++) {
            if (cn->player.group_members[n] == co) {
                cn->player.group_members[n] = 0;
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

        for (n = 0; n < GROUP_MEMBERS; n++) {
            if (cn->player.group_members[n] == 0) {
                cn->player.group_members[n] = co;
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

void do_gtell(Character cn, char *text)
{
    int n, co, found = 0;

    if (!text) {
        cn.log(0, "Group-Tell. Yes. group-tell it will be. But what do you want to tell the other group members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to group-tell, but you only produce a croaking sound.\n");
        return;
    }

    for (n = 0; n < GROUP_MEMBERS; n++) {
        if ((co = cn->player.group_members[n])) {
            if (!Character(co).has_in_group(cn)) {
                cn->player.group_members[n] = 0; // throw out defunct group member
            } else {
                Character(co).log(2, "%s group-tells: \"%s\"\n", cn->name, text);
                found = 1;
            }
        }
    }
    if (found) {
        cn.log(2, "Told the group: \"%s\"\n", text);
        if (cn.is_player()) {
            chlog(cn.nr(), "group-tells \"%s\"", text);
        }
    } else {
        cn.log(0, "You don't have a group to talk to!\n");
    }
}

void do_lag(Character cn, int lag)
{
    if (lag == 0) {
        cn.log(1, "Lag control turned off (was at %d).\n", cn->player.lag_threshold / TICKS);
        cn->player.lag_threshold = 0;
        return;
    }
    if (lag > 20 || lag < 3) {
        cn.log(1, "Lag control needs a value between 3 and 20. Use 0 to turn it off.\n");
        return;
    }
    cn->player.lag_threshold = lag * TICKS;
    cn.log(1, "Lag control will turn you to stone if lag exceeds %d seconds.\n", lag);
}

constexpr HearingToggle no_shout_toggle{
        .flag = CF_NOSHOUT,
        .on_text = "You will no longer hear people #shout.\n",
        .off_text = "You will hear people #shout.\n",
        .name = "noshout",
};

constexpr HearingToggle no_tell_toggle{
        .flag = CF_NOTELL,
        .on_text = "You will no longer hear people #tell you something.\n",
        .off_text = "You will hear if people #tell you something.\n",
        .name = "notell",
};

void do_become_purple(Character cn)
{
    if (globals()->ticker - cn->player.purple_asked < minutes(1) && !(cn->kindred & KIN_PURPLE)) {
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
        cn.set_temple(TEMPLE_OF_THE_PURPLE_ONE);

        cn.update();

        chlog(cn.nr(), "Converted to purple.");

        cn.show_effect(FX_EVILMAGIC);
        cn.show_spell_visual(SPELL_VISUAL_PURPLE);
    } else {
        cn.log(0, "Hmm. Nothing happened.\n");
    }
}

void do_become_skua(Character cn)
{
    int days;

    if (!(cn->kindred & KIN_PURPLE)) {
        cn.log(0, "Hmm. Nothing happened.\n");
        return;
    } else {
        days = (globals()->ticker - cn->player.attack_time) / minutes(1) / 60 / 24;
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
        cn->player.attack_time = 0;
        cn->player.attack_victim = 0;
        cn.set_temple(TEMPLE_OF_SKUA);
        chlog(cn.nr(), "Converted to skua. (%u days elapsed)", days);
        cn.show_effect(FX_EVILMAGIC);
        cn.show_spell_visual(SPELL_VISUAL_SKUA);
    }
}

void do_tell(Character cn, char *con, char *text)
{
    int co;
    char buf[256];

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to speak, but you only produce a croaking sound.\n");
        return;
    }

    co = Character::find(con).nr();
    if (!co) {
        cn.log(0, "Unknown name: %s\n", con);
        return;
    }
    if (!Character(co).is_player() || Character(co)->used != USE_ACTIVE ||
        (Character(co).is_invisible() && cn.invis_level() < Character(co).invis_level()) ||
        (!cn.is_god() && (Character(co).has(CF_NOTELL) || cn.ignored_by(Character(co), 0)))) {
        cn.log(0, "%s is not listening\n", Character(co)->name);
        return;
    }

    /* CS, 991127: Support for AFK <message> */
    if (Character(co)->player.afk) {
        if (Character(co)->player.afk_text[0]) {
            cn.log(0, "%s is away from keyboard; Message:\n", Character(co)->name);
            cn.log(3, "  \"%s\"\n", Character(co)->player.afk_text);
        } else {
            cn.log(0, "%s is away from keyboard.\n", Character(co)->name);
        }
    }

    if (!text) {
        cn.log(0, "I understand that you want to tell %s something. But what?\n", Character(co)->name);
        return;
    }

    if (cn.is_invisible() && cn.invis_level() > Character(co).invis_level()) {
        snprintf(buf, sizeof(buf), "Somebody tells you: \"%.200s\"\n", text);
    } else {
        snprintf(buf, sizeof(buf), "%s tells you: \"%.200s\"\n", cn->name, text);
    }
    Character(co).log(3, "%s", buf);

    cn.log(1, "Told %s: \"%.200s\"\n", Character(co)->name, text);

    if (cn.nr() == co) {
        cn.log(1, "Do you like talking to yourself?\n");
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Told %s: \"%s\"", Character(co)->name, text);
    }
}

int withdraw_transfer_available(Character cn)
{
    return cn->player.bank;
}

void withdraw_transfer_move(Character cn, int v)
{
    cn->gold += v;
    cn->player.bank -= v;
}

constexpr BankTransfer withdraw_transfer{
        .where_text = "Sorry, withdraw works only in banks.\n",
        .negative_text = "If you want to deposit money, then say so!\n",
        .short_text = "Sorry, you don't have that much money in the bank.\n",
        .verb = "withdraw",
        .available = withdraw_transfer_available,
        .move = withdraw_transfer_move,
};

} // namespace

static void run_afk(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).toggle_afk(args[0]);
}

const ChatCommand afk_command{
        .name = "afk",
        .who = Who::any_player,
        .section = &player_section,
        .args = "[<message>]",
        .summary = "away from keyboard",
        .detail = "Marks you as away. Who #tells you is told so, with your message (up to 48 characters) if you gave "
                  "one. Say "
                  "#afk again when you are back.",
        .run = run_afk,
};

static void run_allow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_allow(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand allow_command{
        .name = "allow",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<player>",
        .summary = "who may loot your grave",
        .detail = "Lets that player take the items from your grave after you die. One player at a time; #allow alone "
                  "allows "
                  "nobody again.",
        .run = run_allow,
};

static void run_balance(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_balance(Character(cn));
}

const ChatCommand balance_command{
        .name = "balance",
        .who = Who::any_player,
        .section = &player_section,
        .summary = "bank balance and rent",
        .detail = "In a bank: your account's balance, your depot's rent, and what the bank sold or charged for the "
                  "rent since "
                  "you last asked.",
        .run = run_balance,
};

static void run_bow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_BOW;
}

const ChatCommand bow_command{
        .name = "bow",
        .who = Who::not_shutup,
        .section = &player_section,
        .summary = "you bow",
        .detail = "You bow. Not while the gods keep you quiet.",
        .run = run_bow,
};

static void run_deposit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    deposit_transfer.run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

const ChatCommand deposit_command{
        .name = "deposit",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<gold> [<silver>]",
        .summary = "money into the bank",
        .detail = "In a bank: moves that much money from your purse into your account.",
        .run = run_deposit,
};

static void run_depot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_depot(Character(cn));
}

const ChatCommand depot_command{
        .name = "depot",
        .who = Who::any_player,
        .section = &player_section,
        .summary = "open your bank depot",
        .detail = "In a bank: opens your depot, where you can store up to 62 items for a rent per item.",
        .run = run_depot,
};

static void run_emote(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

const ChatCommand emote_command{
        .name = "emote",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<text>",
        .summary = "act something out",
        .detail = "Everyone near you reads \"<your name> <text>.\", e.g. #emote smiles. The same as #me.",
        .run = run_emote,
};

static void run_fightback(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_fightback(Character(cn));
}

const ChatCommand fightback_command{
        .name = "fightback",
        .who = Who::anyone,
        .section = &player_section,
        .summary = "toggle fighting back",
        .detail = "Switches automatic fighting back on or off: when on (the start), you strike back at whoever attacks "
                  "you.",
        .run = run_fightback,
};

static void run_follow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_follow(Character(cn), arg[1]);
}

const ChatCommand follow_command{
        .name = "follow",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<player>|self",
        .summary = "walk after a player",
        .detail =
                "You walk after that player wherever they go. #follow self stops; #follow alone says whom you follow.",
        .run = run_follow,
};

static void run_gold(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_gold(Character(cn), atoi(arg[1]));
}

const ChatCommand gold_command{
        .name = "gold",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<amount>",
        .summary = "gold from purse to hand",
        .detail =
                "Takes that many gold coins out of your purse onto your mouse cursor, to give to someone or drop. Your "
                "cursor must be empty.",
        .run = run_gold,
};

static void run_group(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_group(Character(cn), arg[1]);
}

const ChatCommand group_command{
        .name = "group",
        .who = Who::any_player,
        .section = &player_section,
        .args = "[<player>]",
        .summary = "group with a player",
        .detail = "Adds the player to your group, or removes them. The group works once both have added each other; up "
                  "to 9 "
                  "others, at most 3 ranks apart (more at the highest ranks). #group alone lists your group with hit "
                  "points, "
                  "endurance and mana.",
        .run = run_group,
};

static void run_gtell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_gtell(Character(cn), args[0]);
}

const ChatCommand gtell_command{
        .name = "gtell",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<text>",
        .summary = "tell your group",
        .detail = "Sends the text to everyone in your group (#group).",
        .run = run_gtell,
};

static void run_help(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    show_help(Character(cn), args[0]);
}

const ChatCommand help_command{
        .name = "help",
        .who = Who::anyone,
        .section = &player_section,
        .args = "[<command>]",
        .summary = "this list, or one command",
        .detail = "#help lists the commands you can use; #help <command> explains one.",
        .run = run_help,
};

static void run_ignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 0);
}

const ChatCommand ignore_command{
        .name = "ignore",
        .who = Who::any_player,
        .section = &player_section,
        .args = "[<player>]",
        .summary = "ignore tells and shouts",
        .detail = "Adds the player to your ignore list, or removes them: you no longer hear their #tell and #shout. Up "
                  "to 10 "
                  "names; #ignore alone shows the list.",
        .run = run_ignore,
};

static void run_iignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 1);
}

const ChatCommand iignore_command{
        .name = "iignore",
        .who = Who::any_player,
        .section = &player_section,
        .args = "[<player>]",
        .summary = "ignore all their talk",
        .detail = "Like #ignore, and you also stop hearing what they say or act out (#emote) near you. A list of its "
                  "own, "
                  "up to 10 names.",
        .run = run_iignore,
};

static void run_lag(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_lag(Character(cn), atoi(arg[1]));
}

const ChatCommand lag_command{
        .name = "lag",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<seconds>",
        .summary = "turn to stone when lagging",
        .detail = "When your connection lags more than that many seconds (3 to 20), your character turns to stone "
                  "until it "
                  "catches up, and nothing can attack it meanwhile. #lag 0 turns it off.",
        .run = run_lag,
};

static void run_me(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

const ChatCommand me_command{
        .name = "me",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<text>",
        .summary = "act something out",
        .detail = "The same as #emote.",
        .run = run_me,
};

static void run_noshout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    no_shout_toggle.toggle(Character(cn));
}

const ChatCommand noshout_command{
        .name = "noshout",
        .who = Who::any_player,
        .section = &player_section,
        .summary = "toggle hearing shouts",
        .detail = "Switches hearing other players' #shout off or on.",
        .run = run_noshout,
};

static void run_notell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    no_tell_toggle.toggle(Character(cn));
}

const ChatCommand notell_command{
        .name = "notell",
        .who = Who::any_player,
        .section = &player_section,
        .summary = "toggle hearing tells",
        .detail = "Switches hearing #tell off or on. Gods still get through.",
        .run = run_notell,
};

static void run_player_password(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(cn), arg[1]);
}

const ChatCommand player_password_command{
        .name = "password",
        .who = Who::anyone,
        .section = &player_section,
        .args = "[<password>]",
        .summary = "set your password",
        .detail =
                "Sets the password this character asks for at login (up to 15 characters). #password alone removes it.",
        .run = run_player_password,
};

static void run_player_purple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_purple(Character(cn));
}

const ChatCommand player_purple_command{
        .name = "purple",
        .who = Who::player_not_god,
        .section = &player_section,
        .summary = "join the Purple One",
        .detail = "Works only right after a priest of the Purple One offers it: you become a player killer, who may "
                  "attack "
                  "and be attacked by other purple players. #skua leaves again.",
        .run = run_player_purple,
};

static void run_player_who(Character c, CommandArgs &a)
{
    int cn = c.nr();
    user_who(Character(cn));
}

const ChatCommand player_who_command{
        .name = "who",
        .who = Who::anyone,
        .section = &player_section,
        .summary = "players online",
        .detail = "Lists the players online with rank and area.",
        .run = run_player_who,
};

static void run_seen(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).tell_last_seen(arg[1]);
}

const ChatCommand seen_command{
        .name = "seen",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<player>",
        .summary = "when a player was last on",
        .detail = "Tells you when that player last logged in or out.",
        .run = run_seen,
};

static void run_shout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).shout(args[0]);
}

const ChatCommand shout_command{
        .name = "shout",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<text>",
        .summary = "talk to all players",
        .detail = "Every player hears it, unless they turned shouts off or ignore you. Costs 50 endurance.",
        .run = run_shout,
};

static void run_skua(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_skua(Character(cn));
}

const ChatCommand skua_command{
        .name = "skua",
        .who = Who::anyone,
        .section = &player_section,
        .summary = "leave the Purple One",
        .detail = "Brings a purple player back to Skua, after 30 days without attacking a player (it says how many are "
                  "left).",
        .run = run_skua,
};

static void run_sort(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).sort_inventory(arg[1]);
}

const ChatCommand sort_command{
        .name = "sort",
        .who = Who::anyone,
        .section = &player_section,
        .args = "[<order>]",
        .summary = "sort your backpack",
        .detail = "Sorts your backpack by letters, the first counting most: w weapons, a armour, p potions and other "
                  "items "
                  "used up, h hit points, e endurance, m mana, v value. Ties go by value. Example: #sort wa.",
        .run = run_sort,
};

static void run_spellignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).toggle_spellignore();
}

const ChatCommand spellignore_command{
        .name = "spellignore",
        .who = Who::any_player,
        .section = &player_section,
        .summary = "don't fight back at spells",
        .detail = "Switches whether a spell cast at you makes you fight back.",
        .run = run_spellignore,
};

static void run_tell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_tell(Character(cn), arg[1], args[1]);
}

const ChatCommand tell_command{
        .name = "tell",
        .who = Who::anyone,
        .section = &player_section,
        .args = "<player> <text>",
        .summary = "tell a player privately",
        .detail = "Only that player reads it. Tells you if they are away (#afk).",
        .run = run_tell,
};

static void run_time(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).show_time();
}

const ChatCommand time_command{
        .name = "time",
        .who = Who::anyone,
        .section = &player_section,
        .summary = "Astonian date and time",
        .detail = "The time and date in Astonia.",
        .run = run_time,
};

static void run_wave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_WAVE;
}

const ChatCommand wave_command{
        .name = "wave",
        .who = Who::not_shutup,
        .section = &player_section,
        .summary = "you wave",
        .detail = "You wave. Not while the gods keep you quiet.",
        .run = run_wave,
};

static void run_withdraw(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    withdraw_transfer.run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

const ChatCommand withdraw_command{
        .name = "withdraw",
        .who = Who::any_player,
        .section = &player_section,
        .args = "<gold> [<silver>]",
        .summary = "money from the bank",
        .detail = "In a bank: moves that much money from your account into your purse.",
        .run = run_withdraw,
};
