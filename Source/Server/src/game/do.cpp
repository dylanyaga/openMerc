/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE
#endif
#ifndef __USE_XOPEN
#define __USE_XOPEN
#endif
#include <unistd.h>
#include <crypt.h>
#include <math.h>

#include <array>

#include "core/server.h"
#include "game/depot.h"
#include "app/app.h"
#include "app/game.h"

int do_is_ignore(int cn, int co, int flag);

int do_is_ignore(int cn, int co, int flag)
{
    int n;

    if (!flag) {
        for (n = 30; n < 39; n++) {
            if (world.chars[co].data[n] == cn) {
                return 1;
            }
        }
    }

    for (n = 50; n < 59; n++) {
        if (world.chars[co].data[n] == cn) {
            return 1;
        }
    }

    return 0;
}

void do_tell(int cn, char *con, char *text)
{
    int co;
    char buf[256];

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to speak, but you only produce a croaking sound.\n");
        return;
    }

    co = Character::find(con).nr();
    if (!co) {
        Character(cn).log(0, "Unknown name: %s\n", con);
        return;
    }
    if (!(world.chars[co].flags & (CF_PLAYER)) || world.chars[co].used != USE_ACTIVE ||
        ((world.chars[co].flags & CF_INVISIBLE) && Character(cn).invis_level() < Character(co).invis_level()) ||
        (!(world.chars[cn].flags & CF_GOD) && ((world.chars[co].flags & CF_NOTELL) || do_is_ignore(cn, co, 0)))) {
        Character(cn).log(0, "%s is not listening\n", world.chars[co].name);
        return;
    }

    /* CS, 991127: Support for AFK <message> */
    if (world.chars[co].data[CHD_AFK]) {
        if (world.chars[co].text[0][0]) {
            Character(cn).log(0, "%s is away from keyboard; Message:\n", world.chars[co].name);
            Character(cn).log(3, "  \"%s\"\n", world.chars[co].text[0]);
        } else {
            Character(cn).log(0, "%s is away from keyboard.\n", world.chars[co].name);
        }
    }

    if (!text) {
        Character(cn).log(0, "I understand that you want to tell %s something. But what?\n", world.chars[co].name);
        return;
    }

    if ((world.chars[cn].flags & CF_INVISIBLE) && Character(cn).invis_level() > Character(co).invis_level()) {
        sprintf(buf, "Somebody tells you: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%s tells you: \"%.200s\"\n", world.chars[cn].name, text);
    }
    Character(co).log(3, "%s", buf);

    Character(cn).log(1, "Told %s: \"%.200s\"\n", world.chars[co].name, text);

    if (cn == co) {
        Character(cn).log(1, "Do you like talking to yourself?\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Told %s: \"%s\"", world.chars[co].name, text);
    }
}

void do_notell(int cn)
{
    world.chars[cn].flags ^= CF_NOTELL;

    if (world.chars[cn].flags & CF_NOTELL) {
        Character(cn).log(1, "You will no longer hear people #tell you something.\n");
    } else {
        Character(cn).log(1, "You will hear if people #tell you something.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set notell to %s", (world.chars[cn].flags & CF_NOTELL) ? "on" : "off");
    }
}

void do_noshout(int cn)
{
    world.chars[cn].flags ^= CF_NOSHOUT;

    if (world.chars[cn].flags & CF_NOSHOUT) {
        Character(cn).log(1, "You will no longer hear people #shout.\n");
    } else {
        Character(cn).log(1, "You will hear people #shout.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set noshout to %s", (world.chars[cn].flags & CF_NOSHOUT) ? "on" : "off");
    }
}

void do_shout(int cn, char *text)
{
    char buf[256];
    int n;

    if (!text) {
        Character(cn).log(0, "Shout. Yes. Shout it will be. But what do you want to shout?\n");
        return;
    }

    if (world.chars[cn].a_end < 50000) {
        Character(cn).log(0, "You're too exhausted to shout!\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to shout, but you only produce a croaking sound.\n");
        return;
    }

    world.chars[cn].a_end -= 50000;

    if (world.chars[cn].flags & CF_INVISIBLE) {
        sprintf(buf, "Somebody shouts: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%.30s shouts: \"%.200s\"\n", world.chars[cn].name, text);
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (((world.chars[n].flags & (CF_PLAYER | CF_USURP)) || world.chars[n].temp == CT_LGUARD) &&
            world.chars[n].used == USE_ACTIVE &&
            ((!(world.chars[n].flags & CF_NOSHOUT) && !do_is_ignore(cn, n, 0)) || (world.chars[cn].flags & CF_GOD))) {
            Character(n).log(3, "%s", buf);
        }
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Shouts \"%s\"", text);
    }
}

void do_itell(int cn, char *text)
{
    int co;

    if (!text) {
        Character(cn).log(0, "Imp-Tell. Yes. imp-tell it will be. But what do you want to tell the other imps?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to imp-tell, but you only produce a croaking sound.\n");
        return;
    }

    if ((world.chars[cn].flags & CF_USURP) && IS_SANECHAR(co = world.chars[cn].data[CHD_USURP])) {
        game().announcer.imps(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", world.chars[cn].name, world.chars[co].name,
                              text);
    } else {
        game().announcer.imps(2, "%.30s imp-tells: \"%.200s\"\n", world.chars[cn].name, text);
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "imp-tells \"%s\"", text);
    }
}

void do_stell(int cn, char *text)
{
    if (!text) {
        Character(cn).log(
                0, "Staff-Tell. Yes. staff-tell it will be. But what do you want to tell the other staff members?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to staff-tell, but you only produce a croaking sound.\n");
        return;
    }

    game().announcer.staff(2, "%.30s staff-tells: \"%.200s\"\n", world.chars[cn].name, text);

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "staff-tells \"%s\"", text);
    }
}

void do_nostaff(int cn)
{
    world.chars[cn].flags ^= CF_NOSTAFF;

    if (world.chars[cn].flags & CF_NOSTAFF) {
        Character(cn).log(1, "You will no longer hear people using #stell.\n");
    } else {
        Character(cn).log(1, "You will hear people using #stell.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set nostaff to %s", (world.chars[cn].flags & CF_NOSTAFF) ? "on" : "off");
    }
}

/* Group tell */
void do_gtell(int cn, char *text)
{
    int n, co, found = 0;

    if (!text) {
        Character(cn).log(
                0, "Group-Tell. Yes. group-tell it will be. But what do you want to tell the other group members?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to group-tell, but you only produce a croaking sound.\n");
        return;
    }

    for (n = CHD_MINGROUP; n <= CHD_MAXGROUP; n++) {
        if ((co = world.chars[cn].data[n])) {
            if (!isgroup(co, cn)) {
                world.chars[cn].data[n] = 0; // throw out defunct group member
            } else {
                Character(co).log(2, "%s group-tells: \"%s\"\n", world.chars[cn].name, text);
                found = 1;
            }
        }
    }
    if (found) {
        Character(cn).log(2, "Told the group: \"%s\"\n", text);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "group-tells \"%s\"", text);
        }
    } else {
        Character(cn).log(0, "You don't have a group to talk to!\n");
    }
}

void do_help(int cn, char *topic)
{
    //             "!        .         .         .         .        !"
    Character(cn).log(1, "The following commands are available:\n");
    Character(cn).log(1, " \n");
    Character(cn).log(1, "#afk <message>         away from keyboard.\n");
    Character(cn).log(1, "#allow <player>        to access your grave.\n");
    Character(cn).log(1, "#bow                   you'll bow.\n");
    Character(cn).log(1, "#fightback             toggle auto-figtback.\n");
    Character(cn).log(1, "#follow <player>|self  you'll follow player.\n");
    Character(cn).log(1, "#gold <amount>         get X gold coins.\n");
    Character(cn).log(1, "#group <player>        group with player.\n");
    Character(cn).log(1, "#gtell <message        tell to your group.\n");
    Character(cn).log(1, "#ignore <player>       ignore that player.\n");
    Character(cn).log(1, "#iignore <player>      ignore normal talk too.\n");
    Character(cn).log(1, "#lag <seconds>         lag control.\n");
    Character(cn).log(1, "#noshout               you won't hear shouts.\n");
    Character(cn).log(1, "#notell                you won't hear tells.\n");
    Character(cn).log(1, "#seen <player>         when last seen here?.\n");
    Character(cn).log(1, "#shout <text>          to all players.\n");
    Character(cn).log(1, "#skua                  leave purple.\n");
    Character(cn).log(1, "#sort <order>          sort inventory.\n");
    Character(cn).log(1, "#spellignore           don't attack if spelled.\n");
    Character(cn).log(1, "#tell <player> <text>  tells player text.\n");
    Character(cn).log(1, "#wave                  you'll wave.\n");
    Character(cn).log(1, "#who                   see who's online.\n");
    Character(cn).log(1, " \n");

    if (world.chars[cn].flags & (CF_POH_LEADER)) {
        Character(cn).log(1, "#poh <player>          add player to POH.\n");
        Character(cn).log(1, "#pol <player>          make plr POH leader.\n");
    }

    Character(cn).log(
            1, "Most of the commands are toggles. That is, use the same command again to turn off the effect. You can "
               "replace the '#' with '/'.\n");
    Character(cn).log(1, " \n");

    if (world.chars[cn].flags & (CF_STAFF | CF_IMP | CF_USURP)) {
        Character(cn).log(2, "Staff Commands:\n");
        Character(cn).log(2, " \n");
        Character(cn).log(2, "#announce <message>    broadcast IMPORTANT msg.\n");
        Character(cn).log(2, "#caution <text>        warn the population.\n");
        Character(cn).log(2, "#info <player>         identify player.\n");
        Character(cn).log(2, "#look <player>         look at player.\n");
        Character(cn).log(2, "#stell <text>          tell all staff members.\n");
        Character(cn).log(2, " \n");
    }

    if (world.chars[cn].flags & (CF_IMP | CF_USURP)) {
        Character(cn).log(3, "Imp Commands:\n");
        Character(cn).log(3, " \n");
        Character(cn).log(3, "#addban <player>       add plr to ban list.\n");
        Character(cn).log(3, "#delban <lineno>       del plr from ban list.\n");
        Character(cn).log(3, "#enemy <NPC><char>     make NPC fight char.\n");
        Character(cn).log(3, "#enter                 fake enter the game.\n");
        Character(cn).log(3, "#exit                  return from #USURP.\n");
        Character(cn).log(3, "#force <char><text>    make him act.\n");
        //do_char_log(cn,3,"#gargoyle              turn self into a garg.\n");
        Character(cn).log(3, "#goto <char>           go to char.\n");
        Character(cn).log(3, "#goto <x> <y>          goto x,y.\n");
        Character(cn).log(3, "#goto n|e|s|w <nnn>    goto <nnn> in dir.\n");
        //do_char_log(cn,3,"#grolm                 turn self into a grolm.\n");
        Character(cn).log(3, "#itell <text>          tell all imps.\n");
        Character(cn).log(3, "#kick <player>         kick player out.\n");
        Character(cn).log(3, "#leave                 fake leave the game.\n");
        Character(cn).log(3, "#listban               show ban list.\n");
        Character(cn).log(3, "#look <player>         look at player.\n");
        Character(cn).log(3, "#luck <player> <val>   set players luck.\n");
        Character(cn).log(3, "#mark <player> <text>  mark a player with notes.\n");
        Character(cn).log(3, "#name <name> <N.Name>  change chars(npcs) names.\n");
        Character(cn).log(3, "#nodesc <player>       remove description.\n");
        Character(cn).log(3, "#nolist <player>       exempt from top 10.\n");
        Character(cn).log(3, "#nostaff               you won't hear #stell.\n");
        Character(cn).log(3, "#nowho <player>        not listed in who.\n");
        Character(cn).log(3, "#npclist <search>      display list of NPCs.\n");
        Character(cn).log(3, "#raise <player> <exp>  give player exps.\n");
        Character(cn).log(3, "#respawn <temp-id>     make npcs id respawn.\n");
        Character(cn).log(3, "#shutup <player>       make unable to talk.\n");
        Character(cn).log(3, "#slap <player>         slap in face.\n");
        Character(cn).log(3, "#sprite <player>       change a player's sprite.\n");
        //do_char_log(cn,3,"#summon <name> [<rank> [<which>]]\n");
        Character(cn).log(3, "#thrall <name> [<rank>] clone slave.\n");
        Character(cn).log(3, "#usurp <ID>            turn self into ID.\n");
        Character(cn).log(3, "#write <text>          make scrolls with text.\n");
        Character(cn).log(3, " \n");
    }
    if (world.chars[cn].flags & (CF_GOD)) {
        Character(cn).log(3, "God Commands:\n");
        Character(cn).log(3, " \n");
        //do_char_log(cn,3,"#build <template>       build mode.\n");
        Character(cn).log(3, "#create <item template> creating items.\n");
        //do_char_log(cn,3,"#creator <player>       make player a Creator.\n");
        Character(cn).log(3, "#ggold <amount>         give money to a player.\n");
        Character(cn).log(3, "#god <player>           make player a God.\n");
        Character(cn).log(3, "#imp <player> <amount>  make player an Imp.\n");
        Character(cn).log(3, "#password <name>        change a plr's passwd.\n");
        Character(cn).log(3, "#perase <player>        total player erase.\n");
        Character(cn).log(3, "#pol <player>           make player POH leader.\n");
        //do_char_log(cn,3,"#race <player> <temp>   new race for a player(avoid).\n");
        Character(cn).log(3, "#save <player>          export login file (export_dir).\n");
        Character(cn).log(3, "#send <player> <target> teleport player to target.\n");
        Character(cn).log(3, "#staff <player>         make a player staffer.\n");
        Character(cn).log(3, "#summon <name> [<rank> [<which>]]\n");
        Character(cn).log(3, "#tavern                 log off quickly.\n");
        Character(cn).log(3, " \n");
    }
    if (world.chars[cn].flags & (CF_GREATERGOD)) {
        Character(cn).log(3, "Greater God Commands:\n");
        Character(cn).log(3, " \n");
        Character(cn).log(3, "#build <template>       build mode.\n");
        Character(cn).log(3, "#creator <player>       make player a Creator.\n");
        Character(cn).log(3, "#greatergod <player>    make player a G-God.\n");
        Character(cn).log(3, "#lookinv <player>       look for items.\n");
        Character(cn).log(3, "#lookdepot <player>     look for items.\n");
        Character(cn).log(3, "#lookequip <player>     look for items.\n");
        Character(cn).log(3, "#steal <player> <item>  Steal item from player.\n");

        Character(cn).log(3, " \n");
    }
}

void do_afk(int cn, char *msg)
{
    if (world.chars[cn].data[CHD_AFK]) {
        Character(cn).log(1, "Back.\n");
        world.chars[cn].data[CHD_AFK] = 0;
    } else {
        world.chars[cn].data[CHD_AFK] = 1;
        if (msg != NULL) {
            Character(cn).log(1, "Away. Use #afk again to show you're back. Message:\n");
            sprintf(world.chars[cn].text[0], "%-.48s", msg);
            Character(cn).log(3, "  \"%s\"\n", world.chars[cn].text[0]);
        } else {
            Character(cn).log(1, "Away. Use #afk again to show you're back.\n");
            world.chars[cn].text[0][0] = '\0';
        }
    }
}

void do_mark(int cn, int co, char *msg)
{
    if (!IS_SANEPLAYER(co)) {
        Character(cn).log(0, "That's not a player\n");
        return;
    }

    if (!msg) {
        Character(cn).log(1, "Removed mark \"%s\" from %s\n", world.chars[co].text[3], world.chars[co].name);
        world.chars[co].text[3][0] = 0;
        return;
    } else {
        strncpy(world.chars[co].text[3], msg, 159);
        world.chars[co].text[3][159] = 0;
        Character(cn).log(1, "Marked %s with \"%s\"\n", world.chars[co].name, world.chars[co].text[3]);
        return;
    }
}

void do_allow(int cn, int co)
{
    world.chars[cn].data[CHD_ALLOW] = co;
    if (co) {
        Character(cn).log(0, "%s is now allowed to access your grave.\n", world.chars[co].name);
    } else {
        Character(cn).log(0, "Nobody may now access your grave.\n");
    }
}

int isgroup(int cn, int co)
{
    int n;

    for (n = 1; n < 10; n++) {
        if (world.chars[cn].data[n] == co) {
            return 1;
        }
    }

    return 0;
}

void do_group(int cn, char *name)
{
    int n, co, tmp, allow;

    if (name[0] == 0) {
        Character(cn).log(1, "Your group consists of:\n");
        Character(cn).log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", world.chars[cn].name,
                          (world.chars[cn].a_hp + 500) / 1000, world.chars[cn].hp[5],
                          (world.chars[cn].a_end + 500) / 1000, world.chars[cn].end[5],
                          (world.chars[cn].a_mana + 500) / 1000, world.chars[cn].mana[5]);
        for (n = 1; n < 10; n++) {
            if ((co = world.chars[cn].data[n]) == 0) {
                continue;
            }
            if (isgroup(co, cn)) {
                Character(cn).log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", world.chars[co].name,
                                  (world.chars[co].a_hp + 500) / 1000, world.chars[co].hp[5],
                                  (world.chars[co].a_end + 500) / 1000, world.chars[co].end[5],
                                  (world.chars[co].a_mana + 500) / 1000, world.chars[co].mana[5]);
            } else {
                Character(cn).log(1, "%-15.15s (not acknowledged)\n", world.chars[co].name);
            }
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            Character(cn).log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn) {
            Character(cn).log(0, "You're automatically part of your own group.\n");
            return;
        }
        if (!(world.chars[co].flags & (CF_PLAYER))) {
            Character(cn).log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        if (world.chars[co].used != USE_ACTIVE ||
            (IS_INVISIBLE(co) && (Character(cn).invis_level() < Character(co).invis_level()))) {
            Character(cn).log(0, "Sorry, %s seems not to be online.\n", name);
            for (n = 1; n < 10; n++) {
                if (world.chars[cn].data[n] == co) {
                    Character(cn).log(0, "Inactive player removed from your group.\n");
                    world.chars[cn].data[n] = 0;
                }
            }
            return;
        }
        for (n = 1; n < 10; n++) {
            if (world.chars[cn].data[n] == co) {
                world.chars[cn].data[n] = 0;
                Character(cn).log(1, "%s removed from your group.\n", world.chars[co].name);
                Character(co).log(0, "You are no longer part of %s's group.\n", world.chars[cn].name);
                return;
            }
        }

        switch (max(Character(cn).rank(), Character(co).rank())) {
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

        if (abs(tmp = Character(cn).rank_diff(Character(co))) > allow) {
            Character(cn).log(0, "Sorry, you cannot group with %s; he is %d ranks %s you. Maximum distance is %d.\n",
                              world.chars[co].name, abs(tmp), tmp > 0 ? "above" : "below", allow);
            return;
        }

        for (n = 1; n < 10; n++) {
            if (world.chars[cn].data[n] == 0) {
                world.chars[cn].data[n] = co;
                Character(cn).log(1, "%s added to your group.\n", world.chars[co].name);
                Character(co).log(0, "You are now part of %s's group.\n", world.chars[cn].name);

                if (isgroup(co, cn)) {
                    Character(cn).log(1, "Two way group established.\n");
                    Character(co).log(1, "Two way group established.\n");
                } else {
                    Character(co).log(0, "Use \"#group %s\" to add her/him to your group.\n", world.chars[cn].name);
                }
                return;
            }
        }
        Character(cn).log(0, "Sorry, I can only handle ten group members.\n");
    }
}

void do_ignore(int cn, char *name, int flag)
{
    int n, co, tmp;

    if (!flag) {
        tmp = 30;
    } else {
        tmp = 50;
    }

    if (name[0] == 0) {
        Character(cn).log(1, "Your ignore group consists of:\n");
        for (n = tmp; n < tmp + 10; n++) {
            if ((co = world.chars[cn].data[n]) == 0) {
                continue;
            }
            Character(cn).log(1, "%15.15s\n", world.chars[co].name);
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            Character(cn).log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn) {
            Character(cn).log(0, "Ignoring yourself won't do you much good.\n");
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (world.chars[cn].data[n] == co) {
                world.chars[cn].data[n] = 0;
                Character(cn).log(1, "%s removed from your ignore group.\n", world.chars[co].name);
                return;
            }
        }
        if (!(world.chars[co].flags & (CF_PLAYER))) {
            Character(cn).log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (world.chars[cn].data[n] == 0) {
                world.chars[cn].data[n] = co;
                Character(cn).log(1, "%s added to your ignore group.\n", world.chars[co].name);
                return;
            }
        }
        Character(cn).log(0, "Sorry, I can only handle ten ignore group members.\n");
    }
}

void do_follow(int cn, char *name)
{
    int co;

    if (name[0] == 0) {
        if ((co = world.chars[cn].data[CHD_FOLLOWING]) != 0) {
            Character(cn).log(1, "You're following %s; type '#follow self' to stop.\n", world.chars[co].name);
        } else {
            Character(cn).log(1, "You're not following anyone.\n");
        }
        return;
    }
    co = Character(cn).find_named(name).nr();
    if (!co) {
        Character(cn).log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    if (co == cn) {
        Character(cn).log(1, "Now following no one.\n");
        world.chars[cn].data[CHD_FOLLOWING] = 0;
        world.chars[cn].goto_x = 0;
        return;
    }
    /* CS, 991127: No #FOLLOW of invisible Imps */
    if (world.chars[co].flags & (CF_INVISIBLE | CF_NOWHO) &&
        Character(co).invis_level() > Character(cn).invis_level()) {
        Character(cn).log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    world.chars[cn].data[CHD_FOLLOWING] = co;
    Character(cn).log(1, "Now following %s.\n", world.chars[co].name);
}

void do_fightback(int cn)
{
    if (world.chars[cn].data[CHD_FIGHTBACK]) {
        world.chars[cn].data[CHD_FIGHTBACK] = 0;
        Character(cn).log(1, "Auto-Fightback enabled.\n");
    } else {
        world.chars[cn].data[CHD_FIGHTBACK] = 1;
        Character(cn).log(1, "Auto-Fightback disabled.\n");
    }
}

void do_deposit(int cn, int g, int s)
{
    int m, v;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        Character(cn).log(0, "Sorry, deposit works only in banks.\n");
        return;
    }
    v = 100 * g + s;
    // DB: very large numbers map to negative signed integers - so this might be confusing as well
    if (v < 0) {
        Character(cn).log(0, "If you want to withdraw money, then say so!\n");
        return;
    }
    if (v > world.chars[cn].gold) {
        Character(cn).log(0, "Sorry, you don't have that much money.\n");
        return;
    }
    world.chars[cn].gold -= v;
    world.chars[cn].data[CHD_BANK] += v;

    Character(cn).update();

    Character(cn).log(1, "You deposited %dG %dS; your new balance is %dG %dS.\n", v / 100, v % 100,
                      world.chars[cn].data[CHD_BANK] / 100, world.chars[cn].data[CHD_BANK] % 100);
}

void do_withdraw(int cn, int g, int s)
{
    int m, v;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        Character(cn).log(0, "Sorry, withdraw works only in banks.\n");
        return;
    }
    v = 100 * g + s;

    if (v < 0) {
        Character(cn).log(0, "If you want to deposit money, then say so!\n");
        return;
    }
    if (v > world.chars[cn].data[CHD_BANK] || v < 0) {
        Character(cn).log(0, "Sorry, you don't have that much money in the bank.\n");
        return;
    }
    world.chars[cn].gold += v;
    world.chars[cn].data[CHD_BANK] -= v;

    Character(cn).update();

    Character(cn).log(1, "You withdraw %dG %dS; your new balance is %dG %dS.\n", v / 100, v % 100,
                      world.chars[cn].data[CHD_BANK] / 100, world.chars[cn].data[CHD_BANK] % 100);
}

void do_balance(int cn)
{
    int m, tmp;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        Character(cn).log(0, "Sorry, balance works only in banks.\n");
        return;
    }
    Character(cn).log(1, "Your balance is %dG %dS.\n", world.chars[cn].data[CHD_BANK] / 100,
                      world.chars[cn].data[CHD_BANK] % 100);

    tmp = Depot(Character(cn)).rent();

    if (tmp) {
        Character(cn).log(1, "The rent for your depot is %dG %dS per Astonian day or %dG %dS per Earth day.\n",
                          tmp / 100, tmp % 100, (tmp * 18) / 100, (tmp * 18) % 100);
    }

    if (world.chars[cn].depot_sold) {
        Character(cn).log(1, "The bank sold %d items from your depot to cover the costs.\n",
                          world.chars[cn].depot_sold);
        world.chars[cn].depot_sold = 0;
    }

    if (world.chars[cn].depot_cost) {
        Character(cn).log(1, "%dG %dS were deducted from your bank account as rent for your depot.\n",
                          world.chars[cn].depot_cost / 100, world.chars[cn].depot_cost % 100);
        world.chars[cn].depot_cost = 0;
    }
}

void do_depot(int cn)
{
    Character(cn).log(
            1,
            "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    Depot(Character(cn)).show(Character(cn));
}

void do_lag(int cn, int lag)
{
    if (lag == 0) {
        Character(cn).log(1, "Lag control turned off (was at %d).\n", world.chars[cn].data[CHD_LAG] / TICKS);
        world.chars[cn].data[CHD_LAG] = 0;
        return;
    }
    if (lag > 20 || lag < 3) {
        Character(cn).log(1, "Lag control needs a value between 3 and 20. Use 0 to turn it off.\n");
        return;
    }
    world.chars[cn].data[CHD_LAG] = lag * TICKS;
    Character(cn).log(1, "Lag control will turn you to stone if lag exceeds %d seconds.\n", lag);
}

void do_god_give(int cn, int co)
{
    int in;

    in = world.chars[cn].citem;

    if (!in) {
        Character(cn).log(0, "You have nothing under your mouse cursor!\n");
        return;
    }

    if (!Character(co).take(Item(in))) {
        Character(cn).log(1, "god_give_char() returned error.\n");
        return;
    }
    Character(cn).log(1, "%s given to %s.\n", world.items[in].name, world.chars[co].name);
    chlog(cn, "IMP: Gave %s (t=%d) to %s (%d)", world.items[in].name, in, world.chars[co].name, co);
    world.chars[cn].citem = 0;
}

void do_gold(int cn, int val)
{
    if (world.chars[cn].citem) {
        Character(cn).log(0, "Please remove the item from your mouse cursor first.\n");
        return;
    }
    if (val < 1) {
        Character(cn).log(0, "That's not very much, is it?\n");
        return;
    }
    val *= 100;
    if (val > world.chars[cn].gold || val < 0) {
        Character(cn).log(0, "You don't have that much gold!\n");
        return;
    }

    world.chars[cn].gold -= val;
    world.chars[cn].citem = 0x80000000 | val;

    Character(cn).update();

    Character(cn).log(1, "You take %dG from your purse.\n", val / 100);
}

void do_emote(int cn, char *text)
{
    if (!text) {
        return;
    }

    if (strchr(text, '%')) {
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You feel guilty.\n");
        chlog(cn, "emote: feels guilty (%s)", text);
    } else if (world.chars[cn].flags & CF_INVISIBLE) // JC: 091200: added anonymous emote
    {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 2, "Somebody %s.\n", text);
        chlog(cn, "emote(inv): %s", text);

    } else {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 2, "%s %s.\n",
                            world.chars[cn].name, text);
        chlog(cn, "emote: %s", text);
    }
}

/*	added by SoulHunter 01.05.2000	*/
void do_create_note(int cn, char *text)
{
    int m, tmp = 132; // empty parchment template = 132

    if (!text) {
        return; // we wont create 'note' if we havent any text
    }
    if (strlen(text) >= 199) {
        return; // we wont create it if text is larger
    }
    // than size of description (200)

    chlog(cn, "created note: %s.", text);

    for (m = 0; m < 40; m++) // looking for free space in inventory
    {
        if (world.chars[cn].item[m] == 0) {
            tmp = Item::create(tmp).nr(); // creating from template 132
            if (tmp)                      // successful
            {
                world.items[tmp].temp = 0;                      // clear template
                strcpy(&world.items[tmp].description[0], text); // copy new description
                world.items[tmp].flags |= IF_NOEXPIRE;
                world.items[tmp].carried = cn; // carried by <cn>
                world.chars[cn].item[m] = tmp; // item is in inventory
            }

            Character(cn).update();
            return;
        }
    }
    // failed to find free space
    Character(cn).log(0, "You failed to create a note. Inventory is full!\n");
    return;
}
/* --SH end */

int dbatoi_self(int cn, const char *text)
{
    if (!text) {
        return cn;
    }
    if (!*text) {
        return cn; // no text means self - easier to do here
    }
    if (isdigit(*text)) {
        return atoi(text);
    } else {
        return Character(cn).find_named(text).nr();
    }
}

int dbatoi(const char *text)
{
    if (!text) {
        return 0;
    }
    if (isdigit(*text)) {
        return atoi(text);
    } else {
        return Character::find(text).nr();
    }
}

void do_become_purple(int cn)
{
    if (world.globals->ticker - world.chars[cn].data[CHD_PURPLEASKED] < TICKS * 60 &&
        !(world.chars[cn].kindred & KIN_PURPLE)) {
        Character(cn).log(0, " \n");
        Character(cn).log(0, "You feel a god leave you. You feel alone. Scared. Unprotected.\n");
        Character(cn).log(0, " \n");
        Character(cn).log(
                0, "Another presence enters your mind. You feel hate. Lust. Rage. A Purple Cloud engulfs you.\n");
        Character(cn).log(0, " \n");
        Character(cn).log(0, "\"THE GOD OF THE PURPLE WELCOMES YOU, MORTAL! MAY YOU BE A GOOD SLAVE!\"\n");
        Character(cn).log(0, " \n");
        Character(cn).log(2, "Player killing flag set. May you enjoy the killing.\n");
        Character(cn).log(0, " \n");
        world.chars[cn].kindred |= KIN_PURPLE;
        world.chars[cn].temple_x = 558;
        world.chars[cn].temple_y = 542;

        Character(cn).update();

        chlog(cn, "Converted to purple.");

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    } else {
        Character(cn).log(0, "Hmm. Nothing happened.\n");
    }
}

void do_stat(int cn)
{
    Character(cn).log(2, "items: %d/%d\n", world.globals->item_cnt, MAXITEM);
    Character(cn).log(2, "chars: %d/%d\n", world.globals->character_cnt, MAXCHARS);
    Character(cn).log(2, "effes: %d/%d\n", world.globals->effect_cnt, MAXEFFECT);

    Character(cn).log(2, "newmoon=%d\n", world.globals->newmoon);
    Character(cn).log(2, "fullmoon=%d\n", world.globals->fullmoon);
    Character(cn).log(2, "mdday=%d (%%28=%d)\n", world.globals->mdday, world.globals->mdday % 28);

    Character(cn).log(2, "mayhem=%s, looting=%s, close=%s, cap=%s, speedy=%s\n",
                      world.globals->flags & GF_MAYHEM ? "yes" : "no", world.globals->flags & GF_LOOTING ? "yes" : "no",
                      world.globals->flags & GF_CLOSEENEMY ? "yes" : "no", world.globals->flags & GF_CAP ? "yes" : "no",
                      world.globals->flags & GF_SPEEDY ? "yes" : "no");
}

void do_enter(int cn)
{
    world.chars[cn].flags &= ~(CF_NOWHO | CF_INVISIBLE);
    game().announcer.announce(Character(cn), Character(), "%s entered the game.\n", world.chars[cn].name);
}

void do_leave(int cn)
{
    game().announcer.announce(Character(cn), Character(), "%s left the game.\n", world.chars[cn].name);
    world.chars[cn].flags |= (CF_NOWHO | CF_INVISIBLE);
}

void do_npclist(int cn, char *name)
{
    int n, foundalive = 0, foundtemp = 0;

    if (!name) {
        Character(cn).log(0, "Gimme a name to work with, dude!\n");
        return;
    }
    if (strlen(name) < 3 || strlen(name) > 35) {
        Character(cn).log(0, "What kind of name is that, dude?\n");
        return;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (!world.chars[n].used) {
            continue;
        }
        if (world.chars[n].flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(world.chars[n].name, name)) {
            continue;
        }

        foundalive++;

        Character(cn).log(1, "C%4d %-20.20s %.20s\n", n, world.chars[n].name, world.chars[n].description);
    }
    for (n = 1; n < MAXTCHARS; n++) {
        if (!world.char_templates[n].used) {
            continue;
        }
        if (world.char_templates[n].flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(world.char_templates[n].name, name)) {
            continue;
        }

        foundtemp++;

        Character(cn).log(1, "T%4d %-20.20s %.20s\n", n, world.char_templates[n].name,
                          world.char_templates[n].description);
    }

    if (foundalive || foundtemp) {
        Character(cn).log(1, " \n");
    }
    Character(cn).log(1, "%d characters, %d templates by that name\n", foundalive, foundtemp);
}

void do_respawn(int cn, int co)
{
    if (co < 1 || co >= MAXTCHARS) {
        Character(cn).log(0, "That template number is a bit strange, don't you think so, dude?\n");
        return;
    }
    world.globals->reset_char = co;
}

void do_list_net(int cn, int co)
{
    int n;

    Character(cn).log(1, "%s is know to log on from the following addresses:\n", world.chars[co].name);

    for (n = 80; n < 90; n++) {
        Character(cn).log(1, "%d.%d.%d.%d\n", world.chars[co].data[n] & 255, (world.chars[co].data[n] >> 8) & 255,
                          (world.chars[co].data[n] >> 16) & 255, (world.chars[co].data[n] >> 24) & 255);
    }
}

void do_list_all_flagged(int cn, unsigned long long flag)
{
    int n;

    for (n = 1; n < MAXCHARS; n++) {
        if (!world.chars[n].used || !IS_PLAYER(n) || !(world.chars[n].flags & flag)) {
            continue;
        }
        Character(cn).log(1, "%04d %s\n", n, world.chars[n].name);
    }
}

void do_make_soulstone(int cn, int cexp)
{
    int in, rank;

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        rank = Ranks::rank_of(cexp);

        sprintf(world.items[in].name, "Soulstone");
        sprintf(world.items[in].reference, "soulstone");
        sprintf(world.items[in].description, "Level %d soulstone, holding %d exp.", rank, cexp);

        world.items[in].data[IDD_SOUL_RANK] = rank;
        world.items[in].data[IDD_SOUL_EXP] = cexp;
        world.items[in].temp = 0;
        world.items[in].driver = IDR_SOULSTONE;

        Character(cn).take(Item(in));
    }
}

void do_become_skua(int cn)
{
    int days;

    if (!(world.chars[cn].kindred & KIN_PURPLE)) {
        Character(cn).log(0, "Hmm. Nothing happened.\n");
        return;
    } else {
        days = (world.globals->ticker - world.chars[cn].data[CHD_ATTACKTIME]) / (60 * TICKS) / 60 / 24;
        if (days < 30) {
            Character(cn).log(0, "You have %u days of penance left.\n", 30 - days);
            return;
        }

        Character(cn).log(0, " \n");
        Character(cn).log(0,
                          "You feel the presence of a god again. You feel protected.  Your desire to kill subsides.\n");
        Character(cn).log(0, " \n");
        Character(cn).log(0, "\"THE GOD SKUA WELCOMES YOU, MORTAL! YOUR BONDS OF SLAVERY ARE BROKEN!\"\n");
        Character(cn).log(0, " \n");
        Character(cn).log(2, "Player killing flag cleared.\n");
        Character(cn).log(0, " \n");

        world.chars[cn].kindred &= ~KIN_PURPLE;
        world.chars[cn].data[CHD_ATTACKTIME] = 0;
        world.chars[cn].data[CHD_ATTACKVICT] = 0;
        world.chars[cn].temple_x = 512;
        world.chars[cn].temple_y = 512;
        chlog(cn, "Converted to skua. (%u days elapsed)", days);
        fx_add_effect(FX_EVILMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }
}

void do_command(int cn, char *ptr)
{
    int n, m;
    int f_c, f_g, f_i, f_s, f_p, f_m, f_u, f_sh, f_gi, f_giu, f_gius, f_pol, f_gg;
    char arg[10][40], *args[10];
    char *cmd;

    for (n = 0; n < 10; n++) {
        args[n] = NULL;
        arg[n][0] = 0;
    }

    for (n = 0; n < 10; n++) {
        m = 0;
        if (*ptr == '\"') {
            ptr++;
            while (*ptr && *ptr != '\"' && m < 39) {
                arg[n][m++] = *ptr++;
            }
            if (*ptr == '"') {
                ptr++;
            }
        } else {
            while (isalnum(*ptr) && m < 39) {
                arg[n][m++] = *ptr++;
            }
        }
        arg[n][m] = 0;
        while (isspace(*ptr)) {
            ptr++;
        }
        if (!*ptr) {
            break;
        }
        args[n] = ptr;
    }

    cmd = arg[0];
    strlower(cmd);

    f_gg = (world.chars[cn].flags & CF_GREATERGOD) != 0; // greater god
    f_c = (world.chars[cn].flags & CF_CREATOR) != 0;     // creator
    f_g = (world.chars[cn].flags & CF_GOD) != 0;         // god
    f_i = (world.chars[cn].flags & CF_IMP) != 0;         // imp
    f_s = (world.chars[cn].flags & CF_STAFF) != 0;       // staff
    f_p = (world.chars[cn].flags & CF_PLAYER) != 0;      // player
    f_u = (world.chars[cn].flags & CF_USURP) != 0;       // usurp
    f_m = !f_p;                                          // mob
    f_sh = (world.chars[cn].flags & CF_SHUTUP) != 0;     // shutup
    f_gi = f_g || f_i;
    f_giu = f_gi || f_u;
    f_gius = f_giu || f_s;
    f_pol = (world.chars[cn].flags & (CF_POH_LEADER | CF_GOD)) != 0;

    switch (cmd[0]) {
    case 'a':
        if (prefix(cmd, "afk") && f_p) {
            do_afk(cn, args[0]);
            return;
        };
        if (prefix(cmd, "allow") && f_p) {
            do_allow(cn, dbatoi(arg[1]));
            return;
        };
        if (prefix(cmd, "announce") && f_gius) {
            game().announcer.announce(Character(cn), Character(cn), "%s\n", args[0]);
            return;
        }
        if (prefix(cmd, "addban") && f_gi) {
            god_add_ban(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'b':
        if (prefix(cmd, "bow") && !f_sh) /*!*/
        {
            world.chars[cn].misc_action = DR_BOW;
            return;
        };
        if (prefix(cmd, "balance") && !f_m) {
            do_balance(cn);
            return;
        }
        if (prefix(cmd, "black") && f_g) {
            god_set_flag(cn, dbatoi(arg[1]), CF_BLACK);
            return;
        }
        if (prefix(cmd, "build") && f_c) {
            god_build(cn, atoi(arg[1]));
            return;
        }
        break;
    case 'c':
        if (prefix(cmd, "cap") && f_g) {
            set_cap(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "caution") && f_gius) {
            game().announcer.caution(Character(cn), Character(cn), "%s\n", args[0]);
            return;
        }
        if (prefix(cmd, "ccp") && f_i) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_CCP);
            return;
        };
        if (prefix(cmd, "closenemey") && f_g) {
            god_set_gflag(cn, GF_CLOSEENEMY);
            return;
        };
        if (prefix(cmd, "create") && f_g) {
            god_create(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "creator") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_CREATOR);
            return;
        };
        break;
    case 'd':
        if (prefix(cmd, "deposit") && !f_m) {
            do_deposit(cn, atoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "depot") && !f_m) {
            do_depot(cn);
            return;
        };
        if (prefix(cmd, "delban") && f_giu) {
            god_del_ban(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "diffi") && f_g) {
            game().builder.set_level(atoi(arg[1]));
            return;
        }
        break;
    case 'e':
        if (prefix(cmd, "effect") && f_g) {
            effectlist(cn);
            return;
        }
        if (prefix(cmd, "emote")) {
            do_emote(cn, args[0]);
            return;
        }
        if (prefix(cmd, "enemy") && f_giu) {
            do_enemy(cn, arg[1], arg[2]);
            return;
        }
        if (prefix(cmd, "enter") && f_gi) {
            do_enter(cn);
            return;
        }
        if (prefix(cmd, "exit") && f_u) {
            god_exit_usurp(cn);
            return;
        };
        if (prefix(cmd, "eras") && f_g) /*!*/
        {
            break;
        };
        if (prefix(cmd, "erase") && f_g) /*!*/
        {
            god_erase(cn, dbatoi(arg[1]), 0);
            return;
        };
        break;
    case 'f':
        if (prefix(cmd, "fightback")) {
            do_fightback(cn);
            return;
        }
        if (prefix(cmd, "follow") && !f_m) {
            do_follow(cn, arg[1]);
            return;
        }
        if (prefix(cmd, "force") && f_giu) {
            god_force(cn, arg[1], args[1]);
            return;
        }
        break;
    case 'g':
        if (prefix(cmd, "gtell") && !f_m) /*!*/
        {
            do_gtell(cn, args[0]);
            return;
        }
        if (prefix(cmd, "gold")) {
            do_gold(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "golden") && f_g) {
            god_set_flag(cn, dbatoi(arg[1]), CF_GOLDEN);
            return;
        }
        if (prefix(cmd, "group") && !f_m) {
            do_group(cn, arg[1]);
            return;
        }
        if (prefix(cmd, "gargoyle") && f_gi) {
            god_gargoyle(cn);
            return;
        }
        if (prefix(cmd, "ggold") && f_g) {
            god_gold_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]), arg[3]);
            return;
        }
        if (prefix(cmd, "give") && f_giu) {
            do_god_give(cn, dbatoi(arg[1]));
            return;
        }
        if (prefix(cmd, "goto") && f_giu) /*!*/
        {
            god_goto(cn, cn, arg[1], arg[2]);
            return;
        }
        if (prefix(cmd, "god") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GOD);
            return;
        }
        if (prefix(cmd, "greatergod") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GREATERGOD);
            return;
        }
        if (prefix(cmd, "greaterinv") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GREATERINV);
            return;
        }
        if (prefix(cmd, "grolm") && f_gi) {
            god_grolm(cn);
            return;
        }
        if (prefix(cmd, "grolminfo") && f_gi) {
            god_grolm_info(cn);
            return;
        }
        if (prefix(cmd, "grolmstart") && f_g) {
            god_grolm_start(cn);
            return;
        }
        break;
    case 'h':
        if (prefix(cmd, "help")) {
            do_help(cn, arg[1]);
            return;
        }
        break;
    case 'i':
        if (prefix(cmd, "ignore") && !f_m) {
            do_ignore(cn, arg[1], 0);
            return;
        }
        if (prefix(cmd, "iignore") && !f_m) {
            do_ignore(cn, arg[1], 1);
            return;
        }
        if (prefix(cmd, "iinfo") && f_g) {
            god_iinfo(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "immortal") && f_u) {
            god_set_flag(cn, cn, CF_IMMORTAL);
            return;
        }
        if (prefix(cmd, "immortal") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_IMMORTAL);
            return;
        }
        if (prefix(cmd, "imp") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_IMP);
            return;
        }
        if (prefix(cmd, "info") && f_gius) {
            god_info(cn, dbatoi_self(cn, arg[1]));
            return;
        }
        if (prefix(cmd, "init") && f_g) {
            game().names.load_names();
            game().names.load_words();
            Character(cn).log(1, "Done.\n");
            return;
        }
        if (prefix(cmd, "infrared") && f_giu) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_INFRARED);
            return;
        }
        if (prefix(cmd, "invisible") && f_giu) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_INVISIBLE);
            return;
        }
        if (prefix(cmd, "ipshow") && f_giu) {
            do_list_net(cn, dbatoi(arg[1]));
            return;
        }
        if (prefix(cmd, "itell") && f_giu) {
            do_itell(cn, args[0]);
            return;
        }
        break;
    case 'k':
        if (prefix(cmd, "kick") && f_giu) {
            god_kick(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'l':
        if (prefix(cmd, "lag") && !f_m) {
            do_lag(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "leave") && f_gi) {
            do_leave(cn);
            return;
        }
        if (prefix(cmd, "light") && f_c) {
            init_lights();
            return;
        };
        if (prefix(cmd, "look") && f_gius) {
            Character(cn).look_at(Character(dbatoi_self(cn, arg[1])), 1, 0, 0);
            return;
        };
        if (prefix(cmd, "lookdepot") && f_gg) {
            god_look_depot(Character(cn), arg[1]);
            return;
        };
        if (prefix(cmd, "lookinv") && f_gg) {
            god_look_inventory(Character(cn), arg[1]);
            return;
        };
        if (prefix(cmd, "lookequip") && f_gg) {
            god_look_equipment(Character(cn), arg[1]);
            return;
        };
        if (prefix(cmd, "looting") && f_g) {
            god_set_gflag(cn, GF_LOOTING);
            return;
        };
        if (prefix(cmd, "lower") && f_g) {
            god_lower_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "luck") && f_giu) {
            god_luck(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "listban") && f_giu) {
            god_list_ban(cn);
            return;
        };
        if (prefix(cmd, "listimps") && f_giu) {
            god_implist(cn);
            return;
        };
        if (prefix(cmd, "listgolden") && f_giu) {
            do_list_all_flagged(cn, CF_GOLDEN);
            return;
        };
        if (prefix(cmd, "listblack") && f_giu) {
            do_list_all_flagged(cn, CF_BLACK);
            return;
        };
        break;
    case 'm':
        if (prefix(cmd, "mayhem") && f_g) {
            god_set_gflag(cn, GF_MAYHEM);
            return;
        };
        if (prefix(cmd, "mark") && f_giu) {
            do_mark(cn, dbatoi(arg[1]), args[1]);
            return;
        };
        if (prefix(cmd, "me")) {
            do_emote(cn, args[0]);
            return;
        };
        if (prefix(cmd, "mirror") && f_giu) {
            god_mirror(cn, arg[1], arg[2]);
            return;
        };
        break;
    case 'n':
        if (prefix(cmd, "noshout") && !f_m) {
            do_noshout(cn);
            return;
        };
        if (prefix(cmd, "nostaff") && f_giu) {
            do_nostaff(cn);
            return;
        };
        if (prefix(cmd, "notell") && !f_m) {
            do_notell(cn);
            return;
        };
        if (prefix(cmd, "name") && f_giu) {
            god_set_name(cn, dbatoi(arg[1]), args[1]);
            return;
        };
        if (prefix(cmd, "nodesc") && f_giu) {
            god_reset_description(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "nolist") && f_gi) {
            god_set_flag(cn, dbatoi(arg[1]), CF_NOLIST);
            return;
        };
        if (prefix(cmd, "noluck") && f_giu) {
            god_luck(cn, dbatoi_self(cn, arg[1]), -atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "nowho") && f_gi) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_NOWHO);
            return;
        };
        if (prefix(cmd, "npclist") && f_giu) {
            do_npclist(cn, args[0]);
            return;
        };
        break;
    case 'p':
        if (prefix(cmd, "passwor") && f_g) {
            break;
        };
        if (prefix(cmd, "password") && f_g) {
            god_change_pass(cn, dbatoi(arg[1]), arg[2]);
            return;
        };
        if (prefix(cmd, "password")) {
            god_change_pass(cn, cn, arg[1]);
            return;
        };
        if (prefix(cmd, "poh") && f_pol) {
            god_set_flag(cn, dbatoi(arg[1]), CF_POH);
            return;
        };
        if (prefix(cmd, "pol") && f_pol) {
            god_set_flag(cn, dbatoi(arg[1]), CF_POH_LEADER);
            return;
        };
        if (prefix(cmd, "prof") && f_g) {
            god_set_flag(cn, cn, CF_PROF);
            return;
        };
        if (prefix(cmd, "purple") && f_g) {
            god_set_purple(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "purpl") && !f_g) {
            break;
        };
        if (prefix(cmd, "purple") && !f_m && !f_g) {
            do_become_purple(cn);
            return;
        };
        if (prefix(cmd, "peras") && f_g) {
            break;
        };
        if (prefix(cmd, "perase") && f_g) {
            god_erase(cn, dbatoi(arg[1]), 1);
            return;
        };
        if (prefix(cmd, "pktcnt") && f_g) {
            game().packet_stats.log();
            return;
        };
        if (prefix(cmd, "pktcl") && f_g) {
            game().command_stats.log();
            return;
        };
        break;
    case 'r':
        if (prefix(cmd, "rac")) {
            break;
        };
        if (prefix(cmd, "rais")) {
            break;
        };
        if (prefix(cmd, "raise") && f_giu) {
            god_raise_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "recall") && f_giu) {
            god_goto(cn, cn, "512", "512");
            return;
        };
        if (prefix(cmd, "respawn") && f_giu) {
            do_respawn(cn, atoi(arg[1]));
            return;
        };
        break;
    case 's':
        if (prefix(cmd, "s")) {
            break;
        };
        if (prefix(cmd, "shout")) {
            do_shout(cn, args[0]);
            return;
        };
        if (prefix(cmd, "safe") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_SAFE);
            return;
        };
        if (prefix(cmd, "save") && f_g) {
            god_save(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "seen")) {
            do_seen(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "send") && f_g) {
            god_goto(cn, dbatoi(arg[1]), arg[2], arg[3]);
            return;
        }
        if (prefix(cmd, "shutup") && f_gius) {
            god_shutup(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "skill") && f_g) {
            god_skill(cn, dbatoi_self(cn, arg[1]), skill_lookup(arg[2]), atoi(arg[3]));
            return;
        };
        if (prefix(cmd, "skua")) {
            do_become_skua(cn);
            return;
        };
        if (prefix(cmd, "slap") && f_giu) {
            god_slap(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "sort")) {
            Character(cn).sort_inventory(arg[1]);
            return;
        };
        if (prefix(cmd, "soulstone") && f_g) {
            do_make_soulstone(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "speedy") && f_g) {
            god_set_gflag(cn, GF_SPEEDY);
            return;
        };
        if (prefix(cmd, "spellignore") && !f_m) {
            do_spellignore(cn);
            return;
        };
        if (prefix(cmd, "sprite") && f_giu) {
            god_spritechange(cn, dbatoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "stell") && f_gius) {
            do_stell(cn, args[0]);
            return;
        };
        if (prefix(cmd, "stat") && f_g) {
            do_stat(cn);
            return;
        };
        if (prefix(cmd, "staff") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_STAFF);
            return;
        };
        if (prefix(cmd, "steal") && f_gg) {
            god_steal(Character(cn), arg[1], arg[2]);
            return;
        };
        if (prefix(cmd, "summon") && f_g) {
            god_summon(cn, arg[1], arg[2], arg[3]);
            return;
        };
        break;
    case 't':
        if (prefix(cmd, "tell")) {
            do_tell(cn, arg[1], args[1]);
            return;
        };
        if (prefix(cmd, "tavern") && f_g && !f_m) {
            god_tavern(cn);
            return;
        };
        if (prefix(cmd, "temple") && f_giu) {
            god_goto(cn, cn, "800", "800");
            return;
        };
        if (prefix(cmd, "thrall") && f_giu) {
            god_thrall(cn, arg[1], arg[2]);
            return;
        };
        if (prefix(cmd, "time")) {
            show_time(cn);
            return;
        };
        if (prefix(cmd, "tinfo") && f_g) {
            god_tinfo(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "top") && f_g) {
            god_top(cn);
            return;
        };
        break;
    case 'u':
        if (prefix(cmd, "u")) {
            break;
        };
        if (prefix(cmd, "unique") && f_g) {
            god_unique(cn);
            return;
        };
        if (prefix(cmd, "usurp") && f_giu) {
            god_usurp(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'w':
        if (prefix(cmd, "who") && f_gius) {
            god_who(cn);
            return;
        };
        if (prefix(cmd, "who")) {
            user_who(cn);
            return;
        };
        if (prefix(cmd, "wave") && !f_sh) {
            world.chars[cn].misc_action = DR_WAVE;
            return;
        };
        if (prefix(cmd, "withdraw") && !f_m) {
            do_withdraw(cn, atoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "write") && f_giu) {
            do_create_note(cn, args[0]);
            return;
        };
        break;
    }
    Character(cn).log(0, "Unknown command #%s\n", cmd);
}

/* The creator password: a player who says it becomes a greater god.
   god_password_hash in server.conf holds its crypt() hash (yescrypt,
   SHA-512, ... or the original DES "k7..." form: crypt() takes the method
   and salt from the hash). Empty or unset: nobody can. */
static int is_god_password(const char *text)
{
    const char *hash = app().config.get("god_password_hash", "");
    const char *res;

    if (!*hash) {
        return 0;
    }
    res = crypt(text, hash);
    return res && res[0] != '*' && strcmp(res, hash) == 0;
}

void do_say(int cn, char *text)
{
    const char *ptr;
    int n, m, in;

    if (world.chars[cn].flags & CF_PLAYER) {
        player_analyser(cn, text);
    }

    if ((world.chars[cn].flags & CF_PLAYER) && *text != '|') {
        world.chars[cn].data[CHD_SAYCOUNT] += CNTSAY;
        if (world.chars[cn].data[CHD_SAYCOUNT] > MAXSAY) {
            Character(cn).log(0, "Oops, you're a bit too fast for me!\n");
            return;
        }
    }

    if (is_god_password(text)) {
        world.chars[cn].flags |= CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;
        Character(cn).log(0, "Yes, Sire, I recognise you!\n");
        game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 0,
                            "openMerc RECOGNISES ITS CREATOR!\n");
        return;
    }

    if ((strcmp(text, "Skua!") == 0 && !(world.chars[cn].kindred & KIN_PURPLE)) ||
        (strcmp(text, "Purple!") == 0 && (world.chars[cn].kindred & KIN_PURPLE))) {
        if (world.chars[cn].luck > 100) {
            if (world.chars[cn].a_hp < world.chars[cn].hp[5] * 200) {
                world.chars[cn].a_hp += 50000 + RANDOM(100000);
                if (world.chars[cn].a_hp > world.chars[cn].hp[5] * 1000) {
                    world.chars[cn].a_hp = world.chars[cn].hp[5] * 1000;
                }
                world.chars[cn].luck -= 25;
            }
            if (world.chars[cn].a_end < world.chars[cn].end[5] * 200) {
                world.chars[cn].a_end += 50000 + RANDOM(100000);
                if (world.chars[cn].a_end > world.chars[cn].end[5] * 1000) {
                    world.chars[cn].a_end = world.chars[cn].end[5] * 1000;
                }
                world.chars[cn].luck -= 10;
            }
            if (world.chars[cn].a_mana < world.chars[cn].mana[5] * 200) {
                world.chars[cn].a_mana += 50000 + RANDOM(100000);
                if (world.chars[cn].a_mana > world.chars[cn].mana[5] * 1000) {
                    world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
                }
                world.chars[cn].luck -= 50;
            }
        }
    }

    if (strcmp(text, "help") == 0) {
        Character(cn).log(0, "Use #help instead.\n");
    }

    // direct log write from client
    if (*text == '|') {
        chlog(cn, "%s", text);
        return;
    }

    if (*text == '#' || *text == '/') {
        do_command(cn, text + 1);
        return;
    }

    ptr = text;

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to say something, but you only produce a croaking sound.\n");
        return;
    }

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[m].flags & MF_UWATER) {
        for (n = 0; n < 20; n++) {
            if ((in = world.chars[cn].spell[n]) != 0 && world.items[in].temp == IT_GREENPILL) {
                break; // blue pill
            }
        }
        if (n == 20) {
            ptr = "Blub!";
        }
    }

    for (n = m = 0; text[n]; n++) {
        if (m == 0 && isalpha(text[n])) {
            m++;
            continue;
        }
        if (m == 1 && isalpha(text[n])) {
            continue;
        }
        if (m == 1 && text[n] == ':') {
            m++;
            continue;
        }
        if (m == 2 && text[n] == ' ') {
            m++;
            continue;
        }
        if (m == 3 && text[n] == '"') {
            m++;
            break;
        }
        m = 0;
    }

    /* CS, 991113: Enable selective seeing of an invisible players' name */
    if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
        game().map.area_say(Character(cn), world.chars[cn].x, world.chars[cn].y, ptr);
    } else {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, ptr);
    }

    if (m == 4) {
        god_slap(0, cn);
        chlog(cn, "Punished for trying to fake another character");
    }
    if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
        chlog(cn, "Says \"%s\" %s", text, ptr != text ? ptr : "");
    }

    /* support for riddles (lab 9) */
    (void)game().riddles.hear(Character(cn), text);
}

void process_options(int cn, char *buf)
{
    char *ptr = buf;
    int s = 0;

    if (*buf == '#') {
        ptr++;
        s = atoi(ptr);
        while (isdigit(*ptr)) {
            ptr++;
        }
        while (*ptr == '#') {
            ptr++;
        }

        memmove(buf, ptr, strlen(ptr) + 1);

        if (s) {
            game().map.area_sound(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, s);
        }
    }
}

void do_sayx(int cn, const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsprintf(buf, format, args);
    va_end(args);

    process_options(cn, buf);

    if (world.chars[cn].flags & (CF_PLAYER)) {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 3, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, buf);
    } else {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, buf);
    }
}

/* CS, 991103: Tell when a certain player last logged on. */
void do_seen(int cn, char *cco)
{
    int co;
    time_t last_date, current_date;
    int days;
    const char *when;
    char interval[50];

    if (!*cco) {
        Character(cn).log(0, "When was WHO last seen?\n");
        return;
    }

    // numeric only for deities
    if (isdigit(*cco) && ((world.chars[cn].flags & (CF_IMP | CF_GOD | CF_USURP)) == 0)) {
        co = 0;
    } else {
        co = dbatoi_self(cn, cco);
    }

    if (!co) {
        Character(cn).log(0, "I've never heard of %s.\n", cco);
        return;
    }

    if (!IS_PLAYER(co)) {
        Character(cn).log(0, "%s is not a player.\n", world.chars[co].name);
        return;
    }

    if (!(world.chars[cn].flags & CF_GOD) && (world.chars[co].flags & CF_GOD)) {
        Character(cn).log(0, "No one knows when the gods where last seen.\n");
        return;
    }

    if (world.chars[cn].flags & (CF_IMP | CF_GOD)) {
        time_t last, now;
        struct tm tlast, tnow, *tmp;

        last = max(world.chars[co].login_date, world.chars[co].logout_date);
        now = merc_time();

        tmp = localtime(&last);
        tlast = *tmp;
        tmp = localtime(&now);
        tnow = *tmp;

        Character(cn).log(
                2, "%s was last seen on %04d-%02d-%02d %02d:%02d:%02d (time now: %04d-%02d-%02d %02d:%02d:%02d)\n",
                world.chars[co].name, tlast.tm_year + 1900, tlast.tm_mon + 1, tlast.tm_mday, tlast.tm_hour,
                tlast.tm_min, tlast.tm_sec, tnow.tm_year + 1900, tnow.tm_mon + 1, tnow.tm_mday, tnow.tm_hour,
                tnow.tm_min, tnow.tm_sec);

        if (world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & CF_INVISIBLE)) {
            Character(cn).log(2, "PS: %s is online right now!\n", world.chars[co].name);
        }

    } else {
        last_date = max(world.chars[co].login_date, world.chars[co].logout_date) / (24 * 3600);
        current_date = merc_time() / (24 * 3600);
        days = current_date - last_date;
        switch (days) {
        case 0:
            when = "earlier today";
            break;
        case 1:
            when = "yesterday";
            break;
        case 2:
            when = "the day before yesterday";
            break;
        default:
            sprintf(interval, "%d days ago", days);
            when = interval;
            break;
        }
        Character(cn).log(1, "%s was last seen %s.\n", world.chars[co].name, when);
    }
}

/* CS, 991204: Do not fight back if spelled */
void do_spellignore(int cn)
{
    world.chars[cn].flags ^= CF_SPELLIGNORE;
    if (world.chars[cn].flags & CF_SPELLIGNORE) {
        Character(cn).log(1, "Now ignoring spell attacks.\n");
    } else {
        Character(cn).log(1, "Now reacting to spell attacks.\n");
    }
}
