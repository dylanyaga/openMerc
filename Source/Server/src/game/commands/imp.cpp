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
 * The # commands #help lists for this section: the imps' commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/commands/command_steps.h"
#include "game/characters/do.h"
#include "game/god/god.h"

namespace {

void do_enter(Character cn)
{
    cn->flags &= ~(CF_NOWHO | CF_INVISIBLE);
    game().announcer.announce(cn, Character(), "%s entered the game.\n", cn->name);
}

void do_god_give(Character cn, Character co)
{
    int in;

    in = cn.hand().item().nr();

    if (cn.hand().empty()) {
        cn.log(0, "You have nothing under your mouse cursor!\n");
        return;
    }
    if (!co.sane() || !co || co->used == USE_EMPTY) { /* "#give 0" gave it to the empty record 0 */
        cn.log(0, "No such character.\n");
        return;
    }

    if (!co.take(Item(in))) {
        cn.log(1, "god_give_char() returned error.\n");
        return;
    }
    cn.log(1, "%s given to %s.\n", Item(in)->name, co->name);
    chlog(cn.nr(), "IMP: Gave %s (t=%d) to %s (%d)", Item(in)->name, in, co->name, co.nr());
    cn.hand().clear();
}

void do_list_net(Character cn, Character co)
{
    int n;

    cn.log(1, "%s is know to log on from the following addresses:\n", co->name);

    for (n = 0; n < LOGIN_NETS; n++) {
        cn.log(1, "%d.%d.%d.%d\n", co->player.login_nets[n] & 255, (co->player.login_nets[n] >> 8) & 255,
               (co->player.login_nets[n] >> 16) & 255, (co->player.login_nets[n] >> 24) & 255);
    }
}

void do_itell(Character cn, char *text)
{
    int co;

    if (!text) {
        cn.log(0, "Imp-Tell. Yes. imp-tell it will be. But what do you want to tell the other imps?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to imp-tell, but you only produce a croaking sound.\n");
        return;
    }

    if (cn.is_usurp() && Character(co = cn->any.usurped_by).sane()) {
        game().announcer.imps(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", cn->name, Character(co)->name, text);
    } else {
        game().announcer.imps(2, "%.30s imp-tells: \"%.200s\"\n", cn->name, text);
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "imp-tells \"%s\"", text);
    }
}

void do_leave(Character cn)
{
    game().announcer.announce(cn, Character(), "%s left the game.\n", cn->name);
    cn->flags |= (CF_NOWHO | CF_INVISIBLE);
}

void do_mark(Character cn, Character co, char *msg)
{
    if (!(co.sane() && co.is_player())) {
        cn.log(0, "That's not a player\n");
        return;
    }

    if (!msg) {
        cn.log(1, "Removed mark \"%s\" from %s\n", co->player.imp_mark, co->name);
        co->player.imp_mark[0] = 0;
        return;
    } else {
        strncpy(co->player.imp_mark, msg, 159);
        co->player.imp_mark[159] = 0;
        cn.log(1, "Marked %s with \"%s\"\n", co->name, co->player.imp_mark);
        return;
    }
}

constexpr HearingToggle no_staff_toggle{
        .flag = CF_NOSTAFF,
        .on_text = "You will no longer hear people using #stell.\n",
        .off_text = "You will hear people using #stell.\n",
        .name = "nostaff",
};

void do_npclist(Character cn, char *name)
{
    int n, foundalive = 0, foundtemp = 0;

    if (!name) {
        cn.log(0, "Gimme a name to work with, dude!\n");
        return;
    }
    if (strlen(name) < 3 || strlen(name) > 35) {
        cn.log(0, "What kind of name is that, dude?\n");
        return;
    }

    for (Character co : Character::all()) {
        if (co.is_player()) {
            continue;
        }
        if (!strstr(co->name, name)) {
            continue;
        }

        foundalive++;

        cn.log(1, "C%4d %-20.20s %.20s\n", co.nr(), co->name, co->description);
    }
    for (n = 1; n < MAXTCHARS; n++) {
        if (!CharTemplate(n)->used) {
            continue;
        }
        if (CharTemplate(n)->flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(CharTemplate(n)->name, name)) {
            continue;
        }

        foundtemp++;

        cn.log(1, "T%4d %-20.20s %s\n", n, CharTemplate(n)->name, CharTemplate(n).standing().c_str());
    }

    if (foundalive || foundtemp) {
        cn.log(1, " \n");
    }
    cn.log(1, "%d characters, %d templates by that name\n", foundalive, foundtemp);
}

void do_respawn(Character cn, Character co)
{
    if (co.nr() < 1 || co.nr() >= MAXTCHARS) {
        cn.log(0, "That template number is a bit strange, don't you think so, dude?\n");
        return;
    }
    globals()->reset_char = co.nr();
}

void do_create_note(Character cn, char *text)
{
    int m, tmp = IT_PARCHMENT; // empty parchment

    if (!text) {
        return; // we wont create 'note' if we havent any text
    }
    if (strlen(text) >= 199) {
        return; // we wont create it if text is larger
    }
    // than size of description (200)

    chlog(cn.nr(), "created note: %s.", text);

    for (m = 0; m < MAXINV; m++) // looking for free space in inventory
    {
        if (cn->item[m] == 0) {
            tmp = Item::create(tmp).nr(); // creating from the parchment template
            if (tmp)                      // successful
            {
                Item(tmp)->temp = 0;                     // clear template
                copy_text(Item(tmp)->description, text); // copy new description
                Item(tmp)->flags |= IF_NOEXPIRE;
                Item(tmp)->carried = cn.nr(); // carried by <cn.nr()>
                cn->item[m] = tmp;            // item is in inventory
            }

            cn.update();
            return;
        }
    }
    // failed to find free space
    cn.log(0, "You failed to create a note. Inventory is full!\n");
    return;
}

} // namespace

static void run_addban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_add_ban(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand addban_command{
        .name = "addban",
        .who = Who::god_imp,
        .section = &imp_section,
        .args = "<player>",
        .summary = "ban a player's networks",
        .detail = "Bans every network (the first three numbers of an address) the player logged in from. #listban "
                  "shows the "
                  "list.",
        .run = run_addban,
};

static void run_ccp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CCP);
}

const ChatCommand ccp_command{
        .name = "ccp",
        .who = Who::imp,
        .section = &imp_section,
        .args = "<char>",
        .summary = "toggle the CCP flag",
        .detail = "Toggles the flag that marks an imp's own body while usurping. For repairs only.",
        .run = run_ccp,
};

static void run_delban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_del_ban(Character(cn), atoi(arg[1]));
}

const ChatCommand delban_command{
        .name = "delban",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<number>",
        .summary = "remove a ban",
        .detail = "Removes that entry (#listban shows the numbers) from the ban list.",
        .run = run_delban,
};

static void run_enemy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_enemy(Character(cn), arg[1], arg[2]);
}

const ChatCommand enemy_command{
        .name = "enemy",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<NPC> [<char>]",
        .summary = "make an NPC fight",
        .detail = "The NPC attacks the character, or stops if it already was its enemy. #enemy <NPC> alone lists its "
                  "enemies.",
        .run = run_enemy,
};

static void run_enter(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_enter(Character(cn));
}

const ChatCommand enter_command{
        .name = "enter",
        .who = Who::god_imp,
        .section = &imp_section,
        .summary = "fake entering the game",
        .detail = "Makes you visible and listed again, and everyone is told you entered.",
        .run = run_enter,
};

static void run_exit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_exit_usurp(Character(cn));
}

const ChatCommand exit_command{
        .name = "exit",
        .who = Who::usurp,
        .section = &imp_section,
        .summary = "end #usurp",
        .detail = "Back to your own body, at the temple; the rights the NPC had are dropped.",
        .run = run_exit,
};

static void run_force(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_force(Character(cn), arg[1], args[1]);
}

const ChatCommand force_command{
        .name = "force",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char> <text>",
        .summary = "make a char say something",
        .detail = "The character says the text as if they had typed it. Only gods may force players.",
        .run = run_force,
};

static void run_gargoyle(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_gargoyle(Character(cn));
}

const ChatCommand gargoyle_command{
        .name = "gargoyle",
        .who = Who::god_imp,
        .section = &imp_section,
        .summary = "play a new gargoyle",
        .detail = "Makes a gargoyle and usurps it (#usurp). #exit to come back.",
        .run = run_gargoyle,
};

static void run_give(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_god_give(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand give_command{
        .name = "give",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char>",
        .summary = "give the held item",
        .detail = "Gives the item on your mouse cursor to the character.",
        .run = run_give,
};

static void run_goto(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(cn), arg[1], arg[2]);
}

const ChatCommand goto_command{
        .name = "goto",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<where>",
        .summary = "go to a char or place",
        .detail = "#goto <char> goes to the character, #goto <x> <y> to a position, #goto n|e|s|w <steps> that far in "
                  "that "
                  "direction.",
        .run = run_goto,
};

static void run_grolm(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm(Character(cn));
}

const ChatCommand grolm_command{
        .name = "grolm",
        .who = Who::god_imp,
        .section = &imp_section,
        .summary = "play a new grolm",
        .detail = "Makes a grolm and usurps it (#usurp). #exit to come back.",
        .run = run_grolm,
};

static void run_grolminfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm_info(Character(cn));
}

const ChatCommand grolminfo_command{
        .name = "grolminfo",
        .who = Who::god_imp,
        .section = &imp_section,
        .summary = "the grolm runner's state",
        .detail = "Where Grolmy the runner is (at home, out, coming back), its runs and the minutes since it was home.",
        .run = run_grolminfo,
};

static void run_imp_immortal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_IMMORTAL);
}

const ChatCommand imp_immortal_command{
        .name = "immortal",
        .who = Who::usurp,
        .section = &imp_section,
        .summary = "toggle immortal (usurping)",
        .detail = "While usurping: makes the NPC you play immortal, or mortal again.",
        .run = run_imp_immortal,
};

static void run_infrared(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INFRARED);
}

const ChatCommand infrared_command{
        .name = "infrared",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "[<char>]",
        .summary = "toggle seeing in the dark",
        .detail = "The character sees in the dark, or no longer does.",
        .run = run_infrared,
};

static void run_invisible(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INVISIBLE);
}

const ChatCommand invisible_command{
        .name = "invisible",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "[<char>]",
        .summary = "toggle invisibility",
        .detail = "Makes the character invisible, or visible again. Only those of a higher level see an invisible "
                  "character.",
        .run = run_invisible,
};

static void run_ipshow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_list_net(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand ipshow_command{
        .name = "ipshow",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player>",
        .summary = "a player's addresses",
        .detail = "The last addresses the player logged in from.",
        .run = run_ipshow,
};

static void run_itell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_itell(Character(cn), args[0]);
}

const ChatCommand itell_command{
        .name = "itell",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<text>",
        .summary = "tell all imps",
        .detail = "Sends the text to every imp and god.",
        .run = run_itell,
};

static void run_kick(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_kick(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand kick_command{
        .name = "kick",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player>",
        .summary = "throw a player out",
        .detail =
                "Logs the player out at once; they cannot log in again until the next Astonian day (about 80 minutes).",
        .run = run_kick,
};

static void run_leave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_leave(Character(cn));
}

const ChatCommand leave_command{
        .name = "leave",
        .who = Who::god_imp,
        .section = &imp_section,
        .summary = "fake leaving the game",
        .detail = "Makes you invisible and hidden from #who, and everyone is told you left.",
        .run = run_leave,
};

static void run_listban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_list_ban(Character(cn));
}

const ChatCommand listban_command{
        .name = "listban",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "show the ban list",
        .detail = "The banned networks, by number.",
        .run = run_listban,
};

static void run_listblack(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_BLACK);
}

const ChatCommand listblack_command{
        .name = "listblack",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "show the black list",
        .detail = "The players on the black list (#black).",
        .run = run_listblack,
};

static void run_listgolden(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_GOLDEN);
}

const ChatCommand listgolden_command{
        .name = "listgolden",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "show the golden list",
        .detail = "The players on the golden list (#golden).",
        .run = run_listgolden,
};

static void run_listimps(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_implist(Character(cn));
}

const ChatCommand listimps_command{
        .name = "listimps",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "show all imps",
        .detail = "Every imp, online or not.",
        .run = run_listimps,
};

static void run_luck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

const ChatCommand luck_command{
        .name = "luck",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player> <value>",
        .summary = "set a player's luck",
        .detail = "Sets the player's luck (#info shows it). #noluck sets it negative.",
        .run = run_luck,
};

static void run_mark(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_mark(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

const ChatCommand mark_command{
        .name = "mark",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player> [<text>]",
        .summary = "a note on a player",
        .detail = "Keeps a note on the player for the gods; #mark <player> alone removes it.",
        .run = run_mark,
};

static void run_mirror(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_mirror(Character(cn), arg[1], arg[2]);
}

const ChatCommand mirror_command{
        .name = "mirror",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player> [<bonus>]",
        .summary = "hostile copy",
        .detail = "Makes a copy of the player beside you that attacks them: their attributes and skills, bare-handed "
                  "with "
                  "their weapon skill plus the bonus, and your weapon and armour values.",
        .run = run_mirror,
};

static void run_name(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_set_name(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

const ChatCommand name_command{
        .name = "name",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char> <name>",
        .summary = "rename a thrall",
        .detail = "Renames one of your thralls (gods: any character); 3 to 35 characters.",
        .run = run_name,
};

static void run_nodesc(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_reset_description(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const ChatCommand nodesc_command{
        .name = "nodesc",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player>",
        .summary = "remove a description",
        .detail = "Replaces the player's description and stops them changing it; again to let them.",
        .run = run_nodesc,
};

static void run_nolist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_NOLIST);
}

const ChatCommand nolist_command{
        .name = "nolist",
        .who = Who::god_imp,
        .section = &imp_section,
        .args = "<player>",
        .summary = "hide from the web lists",
        .detail = "Hides the player from the web site's player lists, or shows them again.",
        .run = run_nolist,
};

static void run_noluck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), -atoi(arg[2]));
}

const ChatCommand noluck_command{
        .name = "noluck",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<player> <value>",
        .summary = "set luck to -value",
        .detail = "Sets the player's luck to minus the value.",
        .run = run_noluck,
};

static void run_nostaff(Character c, CommandArgs &a)
{
    int cn = c.nr();
    no_staff_toggle.toggle(Character(cn));
}

const ChatCommand nostaff_command{
        .name = "nostaff",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "toggle hearing #stell",
        .detail = "Switches hearing #stell off or on.",
        .run = run_nostaff,
};

static void run_nowho(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_NOWHO);
}

const ChatCommand nowho_command{
        .name = "nowho",
        .who = Who::god_imp,
        .section = &imp_section,
        .args = "[<char>]",
        .summary = "toggle hidden from #who",
        .detail = "Hides the character from players' #who, or lists them again.",
        .run = run_nowho,
};

static void run_npclist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_npclist(Character(cn), args[0]);
}

const ChatCommand npclist_command{
        .name = "npclist",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<name>",
        .summary = "find NPCs by name",
        .detail =
                "NPCs (C) and NPC templates (T) whose name contains the text (3 to 35 characters), with their numbers.",
        .run = run_npclist,
};

static void run_raise(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    exp_raise.apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

const ChatCommand raise_command{
        .name = "raise",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char> <exp>",
        .summary = "give experience",
        .detail = "Gives the character that much experience; the player is told.",
        .run = run_raise,
};

static void run_recall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "512", "512");
}

const ChatCommand recall_command{
        .name = "recall",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "go to the temple",
        .detail = "Takes you to the temple at 512,512.",
        .run = run_recall,
};

static void run_respawn(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_respawn(Character(cn), Character(atoi(arg[1])));
}

const ChatCommand respawn_command{
        .name = "respawn",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<template>",
        .summary = "respawn an NPC now",
        .detail = "The NPCs of that character template (#npclist shows the numbers) respawn at once.",
        .run = run_respawn,
};

static void run_slap(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_slap(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const ChatCommand slap_command{
        .name = "slap",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char>",
        .summary = "slap someone",
        .detail = "Costs the character 5 hit points, endurance and mana; everyone near sees it.",
        .run = run_slap,
};

static void run_sprite(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_spritechange(Character(cn), Character(dbatoi(arg[1])), atoi(arg[2]));
}

const ChatCommand sprite_command{
        .name = "sprite",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<char> <0-31>",
        .summary = "change an NPC's look",
        .detail = "Gives the character another sprite set (not 14, which is world graphics). Gods may change players "
                  "too.",
        .run = run_sprite,
};

static void run_temple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "800", "800");
}

const ChatCommand temple_command{
        .name = "temple",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .summary = "go to 800,800",
        .detail = "Takes you to the position 800,800.",
        .run = run_temple,
};

static void run_thrall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_thrall(Character(cn), arg[1], arg[2]);
}

const ChatCommand thrall_command{
        .name = "thrall",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<name> [<rank>]",
        .summary = "NPC copy as thrall",
        .detail = "Makes a harmless copy of an NPC that follows and protects you for up to a week. The second word, a "
                  "rank "
                  "number or another part of the name, picks among NPCs of that name.",
        .run = run_thrall,
};

static void run_usurp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_usurp(Character(cn), Character(dbatoi(arg[1])));
}

const ChatCommand usurp_command{
        .name = "usurp",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<NPC>",
        .summary = "play an NPC",
        .detail = "You play the NPC; your own body waits, away, out of the world. #exit to come back.",
        .run = run_usurp,
};

static void run_write(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_create_note(Character(cn), args[0]);
}

const ChatCommand write_command{
        .name = "write",
        .who = Who::god_imp_usurp,
        .section = &imp_section,
        .args = "<text>",
        .summary = "write a scroll",
        .detail = "Puts a parchment with the text (under 199 characters) in your backpack.",
        .run = run_write,
};
