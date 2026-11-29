/*
 * The # commands (and / ...) players, staff and gods type: the table of
 * names, who may use each and its handler, the lookup, and the commands'
 * own code that nothing else uses (was do.cpp's do_command and the do_*
 * functions only it called). The lookup is the old one: the first entry
 * whose name the typed word abbreviates (prefix()) and whose rank fits
 * wins; an entry without a handler stops the search ("Unknown command"),
 * which keeps short forms like #eras from meaning #erase.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "core/server.h"
#include "game/depot.h"
#include "app/app.h"
#include "app/game.h"
#include "game/commands.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/do.h"
#include "game/effect_kind.h"
#include "game/god/god.h"
#include "game/npc/conversation.h"
#include "game/skills/skill_driver.h"

namespace {

void do_allow(int cn, int co)
{
    world.chars[cn].data[CHD_ALLOW] = co;
    if (co) {
        Character(cn).log(0, "%s is now allowed to access your grave.\n", world.chars[co].name);
    } else {
        Character(cn).log(0, "Nobody may now access your grave.\n");
    }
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

void do_depot(int cn)
{
    Character(cn).log(
            1,
            "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    Depot(Character(cn)).show(Character(cn));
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

void do_enter(int cn)
{
    world.chars[cn].flags &= ~(CF_NOWHO | CF_INVISIBLE);
    game().announcer.announce(Character(cn), Character(), "%s entered the game.\n", world.chars[cn].name);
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
            if (Character(co).has_in_group(Character(cn))) {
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
            (Character(co).is_invisible() && (Character(cn).invis_level() < Character(co).invis_level()))) {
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

                if (Character(co).has_in_group(Character(cn))) {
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
            if (!Character(co).has_in_group(Character(cn))) {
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

    if ((world.chars[cn].flags & CF_USURP) && Character(co = world.chars[cn].data[CHD_USURP]).sane()) {
        game().announcer.imps(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", world.chars[cn].name, world.chars[co].name,
                              text);
    } else {
        game().announcer.imps(2, "%.30s imp-tells: \"%.200s\"\n", world.chars[cn].name, text);
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "imp-tells \"%s\"", text);
    }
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

void do_leave(int cn)
{
    game().announcer.announce(Character(cn), Character(), "%s left the game.\n", world.chars[cn].name);
    world.chars[cn].flags |= (CF_NOWHO | CF_INVISIBLE);
}

void do_list_all_flagged(int cn, unsigned long long flag)
{
    int n;

    for (n = 1; n < MAXCHARS; n++) {
        if (!world.chars[n].used || !Character(n).is_player() || !(world.chars[n].flags & flag)) {
            continue;
        }
        Character(cn).log(1, "%04d %s\n", n, world.chars[n].name);
    }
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

void do_mark(int cn, int co, char *msg)
{
    if (!(Character(co).sane() && Character(co).is_player())) {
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
        (!(world.chars[cn].flags & CF_GOD) &&
         ((world.chars[co].flags & CF_NOTELL) || Character(cn).ignored_by(Character(co), 0)))) {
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

/* ---- the handlers, one per table entry ---- */

static void cmd_afk(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).toggle_afk(args[0]);
}

static void cmd_allow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_allow(cn, dbatoi(arg[1]));
}

static void cmd_announce(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.announce(Character(cn), Character(cn), "%s\n", args[0]);
}

static void cmd_addban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_add_ban(cn, dbatoi(arg[1]));
}

static void cmd_bow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    world.chars[cn].misc_action = DR_BOW;
}

static void cmd_balance(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_balance(cn);
}

static void cmd_black(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, dbatoi(arg[1]), CF_BLACK);
}

static void cmd_build(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_build(cn, atoi(arg[1]));
}

static void cmd_cap(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    game().login.set_limit(Character(cn), atoi(arg[1]));
}

static void cmd_caution(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.caution(Character(cn), Character(cn), "%s\n", args[0]);
}

static void cmd_ccp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_CCP);
}

static void cmd_closenemey(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(cn, GF_CLOSEENEMY);
}

static void cmd_create(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_create(cn, atoi(arg[1]));
}

static void cmd_creator(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_CREATOR);
}

static void cmd_deposit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_deposit(cn, atoi(arg[1]), atoi(arg[2]));
}

static void cmd_depot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_depot(cn);
}

static void cmd_delban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_del_ban(cn, atoi(arg[1]));
}

static void cmd_diffi(Character c, CommandArgs &a)
{
    auto &arg = a.arg;
    game().builder.set_level(atoi(arg[1]));
}

static void cmd_effect(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).effectlist();
}

static void cmd_emote(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(cn, args[0]);
}

static void cmd_enemy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_enemy(cn, arg[1], arg[2]);
}

static void cmd_enter(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_enter(cn);
}

static void cmd_exit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_exit_usurp(cn);
}

static void cmd_erase(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(cn, dbatoi(arg[1]), 0);
}

static void cmd_fightback(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_fightback(cn);
}

static void cmd_follow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_follow(cn, arg[1]);
}

static void cmd_force(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_force(cn, arg[1], args[1]);
}

static void cmd_gtell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_gtell(cn, args[0]);
}

static void cmd_gold(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_gold(cn, atoi(arg[1]));
}

static void cmd_golden(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, dbatoi(arg[1]), CF_GOLDEN);
}

static void cmd_group(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_group(cn, arg[1]);
}

static void cmd_gargoyle(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_gargoyle(cn);
}

static void cmd_ggold(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_gold_char(cn, Character(cn).char_from_arg(arg[1]), atoi(arg[2]), arg[3]);
}

static void cmd_give(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_god_give(cn, dbatoi(arg[1]));
}

static void cmd_goto(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(cn, cn, arg[1], arg[2]);
}

static void cmd_god(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_GOD);
}

static void cmd_greatergod(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_GREATERGOD);
}

static void cmd_greaterinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_GREATERINV);
}

static void cmd_grolm(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm(cn);
}

static void cmd_grolminfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm_info(cn);
}

static void cmd_grolmstart(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm_start(cn);
}

static void cmd_help(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_help(cn, arg[1]);
}

static void cmd_ignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(cn, arg[1], 0);
}

static void cmd_iignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(cn, arg[1], 1);
}

static void cmd_iinfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_iinfo(cn, atoi(arg[1]));
}

static void cmd_immortal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(cn, cn, CF_IMMORTAL);
}

static void cmd_immortal2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_IMMORTAL);
}

static void cmd_imp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_IMP);
}

static void cmd_info(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_info(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_init(Character c, CommandArgs &a)
{
    int cn = c.nr();
    game().names.load_names();
    game().names.load_words();
    Character(cn).log(1, "Done.\n");
}

static void cmd_infrared(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_INFRARED);
}

static void cmd_invisible(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_INVISIBLE);
}

static void cmd_ipshow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_list_net(cn, dbatoi(arg[1]));
}

static void cmd_itell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_itell(cn, args[0]);
}

static void cmd_kick(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_kick(cn, dbatoi(arg[1]));
}

static void cmd_lag(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_lag(cn, atoi(arg[1]));
}

static void cmd_leave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_leave(cn);
}

static void cmd_light(Character c, CommandArgs &a)
{
    game().populator.init_lights();
}

static void cmd_look(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).look_at(Character(Character(cn).char_from_arg(arg[1])), 1, 0, 0);
}

static void cmd_lookdepot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_look_depot(Character(cn), arg[1]);
}

static void cmd_lookinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_look_inventory(Character(cn), arg[1]);
}

static void cmd_lookequip(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_look_equipment(Character(cn), arg[1]);
}

static void cmd_looting(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(cn, GF_LOOTING);
}

static void cmd_lower(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_lower_char(cn, Character(cn).char_from_arg(arg[1]), atoi(arg[2]));
}

static void cmd_luck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(cn, Character(cn).char_from_arg(arg[1]), atoi(arg[2]));
}

static void cmd_listban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_list_ban(cn);
}

static void cmd_listimps(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_implist(cn);
}

static void cmd_listgolden(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(cn, CF_GOLDEN);
}

static void cmd_listblack(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(cn, CF_BLACK);
}

static void cmd_mayhem(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(cn, GF_MAYHEM);
}

static void cmd_mark(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_mark(cn, dbatoi(arg[1]), args[1]);
}

static void cmd_me(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(cn, args[0]);
}

static void cmd_mirror(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_mirror(cn, arg[1], arg[2]);
}

static void cmd_noshout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_noshout(cn);
}

static void cmd_nostaff(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_nostaff(cn);
}

static void cmd_notell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_notell(cn);
}

static void cmd_name(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_set_name(cn, dbatoi(arg[1]), args[1]);
}

static void cmd_nodesc(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_reset_description(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_nolist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, dbatoi(arg[1]), CF_NOLIST);
}

static void cmd_noluck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(cn, Character(cn).char_from_arg(arg[1]), -atoi(arg[2]));
}

static void cmd_nowho(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_NOWHO);
}

static void cmd_npclist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_npclist(cn, args[0]);
}

static void cmd_password(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(cn, dbatoi(arg[1]), arg[2]);
}

static void cmd_password2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(cn, cn, arg[1]);
}

static void cmd_poh(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, dbatoi(arg[1]), CF_POH);
}

static void cmd_pol(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, dbatoi(arg[1]), CF_POH_LEADER);
}

static void cmd_prof(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(cn, cn, CF_PROF);
}

static void cmd_purple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_purple(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_purple2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_purple(cn);
}

static void cmd_perase(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(cn, dbatoi(arg[1]), 1);
}

static void cmd_pktcnt(Character c, CommandArgs &a)
{
    game().packet_stats.log();
}

static void cmd_pktcl(Character c, CommandArgs &a)
{
    game().command_stats.log();
}

static void cmd_raise(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_raise_char(cn, Character(cn).char_from_arg(arg[1]), atoi(arg[2]));
}

static void cmd_recall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(cn, cn, "512", "512");
}

static void cmd_respawn(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_respawn(cn, atoi(arg[1]));
}

static void cmd_shout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).shout(args[0]);
}

static void cmd_safe(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_SAFE);
}

static void cmd_save(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_save(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_seen(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).tell_last_seen(arg[1]);
}

static void cmd_send(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(cn, dbatoi(arg[1]), arg[2], arg[3]);
}

static void cmd_shutup(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_shutup(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_skill(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_skill(cn, Character(cn).char_from_arg(arg[1]), skill_lookup(arg[2]), atoi(arg[3]));
}

static void cmd_skua(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_skua(cn);
}

static void cmd_slap(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_slap(cn, Character(cn).char_from_arg(arg[1]));
}

static void cmd_sort(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).sort_inventory(arg[1]);
}

static void cmd_soulstone(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_make_soulstone(cn, atoi(arg[1]));
}

static void cmd_speedy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(cn, GF_SPEEDY);
}

static void cmd_spellignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).toggle_spellignore();
}

static void cmd_sprite(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_spritechange(cn, dbatoi(arg[1]), atoi(arg[2]));
}

static void cmd_stell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_stell(cn, args[0]);
}

static void cmd_stat(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_stat(cn);
}

static void cmd_staff(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(cn, Character(cn).char_from_arg(arg[1]), CF_STAFF);
}

static void cmd_steal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_steal(Character(cn), arg[1], arg[2]);
}

static void cmd_summon(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_summon(cn, arg[1], arg[2], arg[3]);
}

static void cmd_tell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_tell(cn, arg[1], args[1]);
}

static void cmd_tavern(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_tavern(cn);
}

static void cmd_temple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(cn, cn, "800", "800");
}

static void cmd_thrall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_thrall(cn, arg[1], arg[2]);
}

static void cmd_time(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).show_time();
}

static void cmd_tinfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_tinfo(cn, atoi(arg[1]));
}

static void cmd_top(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_top(cn);
}

static void cmd_unique(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_unique(cn);
}

static void cmd_usurp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_usurp(cn, dbatoi(arg[1]));
}

static void cmd_who(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_who(cn);
}

static void cmd_who2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    user_who(cn);
}

static void cmd_wave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    world.chars[cn].misc_action = DR_WAVE;
}

static void cmd_withdraw(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_withdraw(cn, atoi(arg[1]), atoi(arg[2]));
}

static void cmd_write(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_create_note(cn, args[0]);
}

} // namespace

const GodCommand god_commands[] = {
        {"afk", Who::any_player, cmd_afk},
        {"allow", Who::any_player, cmd_allow},
        {"announce", Who::god_imp_usurp_staff, cmd_announce},
        {"addban", Who::god_imp, cmd_addban},
        {"bow", Who::not_shutup, cmd_bow},
        {"balance", Who::any_player, cmd_balance},
        {"black", Who::god, cmd_black},
        {"build", Who::creator, cmd_build},
        {"cap", Who::god, cmd_cap},
        {"caution", Who::god_imp_usurp_staff, cmd_caution},
        {"ccp", Who::imp, cmd_ccp},
        {"closenemey", Who::god, cmd_closenemey},
        {"create", Who::god, cmd_create},
        {"creator", Who::greater_god, cmd_creator},
        {"deposit", Who::any_player, cmd_deposit},
        {"depot", Who::any_player, cmd_depot},
        {"delban", Who::god_imp_usurp, cmd_delban},
        {"diffi", Who::god, cmd_diffi},
        {"effect", Who::god, cmd_effect},
        {"emote", Who::anyone, cmd_emote},
        {"enemy", Who::god_imp_usurp, cmd_enemy},
        {"enter", Who::god_imp, cmd_enter},
        {"exit", Who::usurp, cmd_exit},
        {"eras", Who::god, nullptr},
        {"erase", Who::god, cmd_erase},
        {"fightback", Who::anyone, cmd_fightback},
        {"follow", Who::any_player, cmd_follow},
        {"force", Who::god_imp_usurp, cmd_force},
        {"gtell", Who::any_player, cmd_gtell},
        {"gold", Who::anyone, cmd_gold},
        {"golden", Who::god, cmd_golden},
        {"group", Who::any_player, cmd_group},
        {"gargoyle", Who::god_imp, cmd_gargoyle},
        {"ggold", Who::god, cmd_ggold},
        {"give", Who::god_imp_usurp, cmd_give},
        {"goto", Who::god_imp_usurp, cmd_goto},
        {"god", Who::god, cmd_god},
        {"greatergod", Who::greater_god, cmd_greatergod},
        {"greaterinv", Who::greater_god, cmd_greaterinv},
        {"grolm", Who::god_imp, cmd_grolm},
        {"grolminfo", Who::god_imp, cmd_grolminfo},
        {"grolmstart", Who::god, cmd_grolmstart},
        {"help", Who::anyone, cmd_help},
        {"ignore", Who::any_player, cmd_ignore},
        {"iignore", Who::any_player, cmd_iignore},
        {"iinfo", Who::god, cmd_iinfo},
        {"immortal", Who::usurp, cmd_immortal},
        {"immortal", Who::god, cmd_immortal2},
        {"imp", Who::god, cmd_imp},
        {"info", Who::god_imp_usurp_staff, cmd_info},
        {"init", Who::god, cmd_init},
        {"infrared", Who::god_imp_usurp, cmd_infrared},
        {"invisible", Who::god_imp_usurp, cmd_invisible},
        {"ipshow", Who::god_imp_usurp, cmd_ipshow},
        {"itell", Who::god_imp_usurp, cmd_itell},
        {"kick", Who::god_imp_usurp, cmd_kick},
        {"lag", Who::any_player, cmd_lag},
        {"leave", Who::god_imp, cmd_leave},
        {"light", Who::creator, cmd_light},
        {"look", Who::god_imp_usurp_staff, cmd_look},
        {"lookdepot", Who::greater_god, cmd_lookdepot},
        {"lookinv", Who::greater_god, cmd_lookinv},
        {"lookequip", Who::greater_god, cmd_lookequip},
        {"looting", Who::god, cmd_looting},
        {"lower", Who::god, cmd_lower},
        {"luck", Who::god_imp_usurp, cmd_luck},
        {"listban", Who::god_imp_usurp, cmd_listban},
        {"listimps", Who::god_imp_usurp, cmd_listimps},
        {"listgolden", Who::god_imp_usurp, cmd_listgolden},
        {"listblack", Who::god_imp_usurp, cmd_listblack},
        {"mayhem", Who::god, cmd_mayhem},
        {"mark", Who::god_imp_usurp, cmd_mark},
        {"me", Who::anyone, cmd_me},
        {"mirror", Who::god_imp_usurp, cmd_mirror},
        {"noshout", Who::any_player, cmd_noshout},
        {"nostaff", Who::god_imp_usurp, cmd_nostaff},
        {"notell", Who::any_player, cmd_notell},
        {"name", Who::god_imp_usurp, cmd_name},
        {"nodesc", Who::god_imp_usurp, cmd_nodesc},
        {"nolist", Who::god_imp, cmd_nolist},
        {"noluck", Who::god_imp_usurp, cmd_noluck},
        {"nowho", Who::god_imp, cmd_nowho},
        {"npclist", Who::god_imp_usurp, cmd_npclist},
        {"passwor", Who::god, nullptr},
        {"password", Who::god, cmd_password},
        {"password", Who::anyone, cmd_password2},
        {"poh", Who::poh_leader, cmd_poh},
        {"pol", Who::poh_leader, cmd_pol},
        {"prof", Who::god, cmd_prof},
        {"purple", Who::god, cmd_purple},
        {"purpl", Who::not_god, nullptr},
        {"purple", Who::player_not_god, cmd_purple2},
        {"peras", Who::god, nullptr},
        {"perase", Who::god, cmd_perase},
        {"pktcnt", Who::god, cmd_pktcnt},
        {"pktcl", Who::god, cmd_pktcl},
        {"rac", Who::anyone, nullptr},
        {"rais", Who::anyone, nullptr},
        {"raise", Who::god_imp_usurp, cmd_raise},
        {"recall", Who::god_imp_usurp, cmd_recall},
        {"respawn", Who::god_imp_usurp, cmd_respawn},
        {"s", Who::anyone, nullptr},
        {"shout", Who::anyone, cmd_shout},
        {"safe", Who::god, cmd_safe},
        {"save", Who::god, cmd_save},
        {"seen", Who::anyone, cmd_seen},
        {"send", Who::god, cmd_send},
        {"shutup", Who::god_imp_usurp_staff, cmd_shutup},
        {"skill", Who::god, cmd_skill},
        {"skua", Who::anyone, cmd_skua},
        {"slap", Who::god_imp_usurp, cmd_slap},
        {"sort", Who::anyone, cmd_sort},
        {"soulstone", Who::god, cmd_soulstone},
        {"speedy", Who::god, cmd_speedy},
        {"spellignore", Who::any_player, cmd_spellignore},
        {"sprite", Who::god_imp_usurp, cmd_sprite},
        {"stell", Who::god_imp_usurp_staff, cmd_stell},
        {"stat", Who::god, cmd_stat},
        {"staff", Who::god, cmd_staff},
        {"steal", Who::greater_god, cmd_steal},
        {"summon", Who::god, cmd_summon},
        {"tell", Who::anyone, cmd_tell},
        {"tavern", Who::god_player, cmd_tavern},
        {"temple", Who::god_imp_usurp, cmd_temple},
        {"thrall", Who::god_imp_usurp, cmd_thrall},
        {"time", Who::anyone, cmd_time},
        {"tinfo", Who::god, cmd_tinfo},
        {"top", Who::god, cmd_top},
        {"u", Who::anyone, nullptr},
        {"unique", Who::god, cmd_unique},
        {"usurp", Who::god_imp_usurp, cmd_usurp},
        {"who", Who::god_imp_usurp_staff, cmd_who},
        {"who", Who::anyone, cmd_who2},
        {"wave", Who::not_shutup, cmd_wave},
        {"withdraw", Who::any_player, cmd_withdraw},
        {"write", Who::god_imp_usurp, cmd_write},
};
const int god_command_count = (int)(sizeof(god_commands) / sizeof(god_commands[0]));

bool command_allowed(Who who, unsigned long long flags)
{
    bool f_gg = (flags & CF_GREATERGOD) != 0; // greater god
    bool f_c = (flags & CF_CREATOR) != 0;     // creator
    bool f_g = (flags & CF_GOD) != 0;         // god
    bool f_i = (flags & CF_IMP) != 0;         // imp
    bool f_s = (flags & CF_STAFF) != 0;       // staff
    bool f_p = (flags & CF_PLAYER) != 0;      // player
    bool f_u = (flags & CF_USURP) != 0;       // usurp
    bool f_m = !f_p;                          // mob
    bool f_sh = (flags & CF_SHUTUP) != 0;     // shutup
    bool f_gi = f_g || f_i;
    bool f_giu = f_gi || f_u;
    bool f_gius = f_giu || f_s;
    bool f_pol = (flags & (CF_POH_LEADER | CF_GOD)) != 0;

    switch (who) {
    case Who::anyone:
        return true;
    case Who::any_player:
        return !f_m;
    case Who::god:
        return f_g;
    case Who::god_imp:
        return f_gi;
    case Who::god_imp_usurp:
        return f_giu;
    case Who::god_imp_usurp_staff:
        return f_gius;
    case Who::greater_god:
        return f_gg;
    case Who::creator:
        return f_c;
    case Who::imp:
        return f_i;
    case Who::usurp:
        return f_u;
    case Who::not_shutup:
        return !f_sh;
    case Who::poh_leader:
        return f_pol;
    case Who::not_god:
        return !f_g;
    case Who::player_not_god:
        return !f_m && !f_g;
    case Who::god_player:
        return f_g && !f_m;
    }
    return false;
}

void Character::command(char *ptr) const
{
    int n, m;
    CommandArgs a;
    auto &arg = a.arg;
    auto &args = a.args;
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

    for (n = 0; n < god_command_count; n++) {
        const GodCommand &e = god_commands[n];
        if (prefix(cmd, e.name) && command_allowed(e.who, rec().flags)) {
            if (!e.run) {
                break;
            }
            e.run(*this, a);
            return;
        }
    }
    log(0, "Unknown command #%s\n", cmd);
}
