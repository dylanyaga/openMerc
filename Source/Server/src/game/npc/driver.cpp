/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/npc/npc_brain.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"

/*
   DATA 0-9 is for exclusive drivers as MERCHANT

   DATA usage by all NPC drivers

   10-18:  patrol-stops, using m=x+y*MAPX
   19:     next stop
   20-23:  doors to close
   24:     prevent fight mode, -1=defend evil, 0=no interference, 1=defend good
   25:     special driver
   26:     special sub-driver
   27:     last time we got stop command (password logic)
   28:     exp earned since creation (GHOST COMPANION et al)
   29:     resting position (x+y*MAPX)
   30:     resting dir (what a waste of space)
   31:     protect character created from template X
   32-35:  lights to keep burning
   36:     frust timer. if above 100, char will use NPC-magic (teleport etc.) to reach objective
   37-40:  last character we talked to. set 37 to !=0 to activate talking
   41:     turn on/off lights from this template if daylight on/off
   42:     group
   43-46:  if 43 is set attack everyone NOT member of one of the groups 43-46
   47:     get and destroy/donate garbage
   48:     say text on death with this probability (X%)
   49:     wants item X
   50:     teaches skill X in exchange for item (raises it to 1)
   51:     raises EXP by X in exchange for item
   52:     shout for help if attacked, using code X
   53:     come to help if called by code X
   54:     place of shout
   55:     timeout for shout, if 54 is zero and 55 is set, WE shouted for help
   56:     timeout2 for greet
   57:     rest time between patrol (used by driver)
   58:     importance of current job (for better endurance management) (0=low, 1=medium, 2=high)
   59:     help all members of group X
   60:     random walk, time between walks
   61:     time elapsed
   62:     create light: 0=never, 1=when dark, 2=when dark and not resting, 3=when dark and fighting
   63:     obey and protect character X (CHD_MASTER)
   64:     self destruct in X ticks (CHD_COMPANION??)
   65:     friend is under attack - help by magic etc.
   66:     gives item X in exchange for item from 49
   67:     timeout for greeting
   68:     value of knowledge (CHD_ATTACKTIME??)
   69:     follow character X (CHD_ATTACKVICT??)
   70:     last time we called our god for help
   71:     talkativity (CHD_TALKATIVE)
   72:     area of knowledge
   73:     random walk: max distance to origin
   74:     last time we created a ghost
   75:     last time we stunned someone
   76:     last known position of an enemy
   77:     timeout for 76
   78:     attacked by invisible
   79:     rest time between patrol (value from admin interface)
   80-91:  characters on kill list
   92:     no-sleep bonus
   93:     attack distance (gets warning first)
   94:     last warning time
   95:     keyword action, 1=wait for password and attack if not given, 2=dont attack anyone further away then [93] from resting position
   96:     queued spells
   97:     being usurped by
   98:     GC no-see-master timeout
   99:     used by populate

   TEXT usage by all NPC drivers
   0:      killed enemy %1
   1:      attacking new enemy %1
   2:      greeting %1
   3:      killed by %1
   4:      shouting for help (against %1)
   5:      coming to help %1
   6:      keyword                 -|
   7:      reaction to keyword      |
   8:      warning message         -|
   9:      abused as memory of already searched graves. i know, i know, bad style and all...
 */

// ***************************************
// *         Helper Routines             *
// ***************************************

int GenericBrain::frust_x_off(int f)
{
    switch (f % 5) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return -1;
    case 3:
        return 2;
    case 4:
        return -2;
    default:
        return 0;
    }
}

int GenericBrain::frust_y_off(int f)
{
    switch ((f / 5) % 5) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return -1;
    case 3:
        return 2;
    case 4:
        return -2;
    default:
        return 0;
    }
}

int npc_dist(int cn, int co)
{
    return max(abs(world.chars[cn].x - world.chars[co].x), abs(world.chars[cn].y - world.chars[co].y));
}

int npc_add_enemy(int cn, int co, int always)
{
    int n, idx, d1, d2, cc;

    // don't attack anyone of the same group. Never, never, never.
    if (world.chars[cn].data[CHD_GROUP] == world.chars[co].data[CHD_GROUP]) {
        return 0;
    }
    // Group 1 mobs shall not attack ghost companions.
    // Ishtar said 65536 to 65536+4096, I hope this is OK.
    if (!always && (world.chars[cn].data[CHD_GROUP] == 1) && (world.chars[co].data[CHD_GROUP] & 0x10000)) {
        return 0;
    }

    if (!always && (world.chars[cn].points_tot + 500) * 25 < world.chars[co].points_tot) {
        return 0;
    }

    world.chars[cn].data[NPD_ENEMYPOS] = world.chars[co].x + world.chars[co].y * MAPX;
    world.chars[cn].data[NPD_ENEMYPOSTIME] = world.globals->ticker;

    cc = world.chars[cn].attack_cn;

    d1 = npc_dist(cn, cc);
    d2 = npc_dist(cn, co);

    if (!world.chars[cn].attack_cn || (d1 > d2 && (world.globals->flags & GF_CLOSEENEMY)) ||
        (d1 == d2 && (!cc || world.chars[cc].attack_cn != cn) && world.chars[co].attack_cn == cn)) {
        world.chars[cn].attack_cn = co;
        world.chars[cn].goto_x = 0; // cancel goto (patrol) as well
        world.chars[cn].data[NPD_JOBPRIO] = 2;
    }

    idx = co | (Character(co).identity() << 16);

    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
        if (world.chars[cn].data[n] == idx) {
            return 0;
        }
    }

    for (n = CHD_ENEMYZZZ; n > CHD_ENEMY1ST; n--) {
        world.chars[cn].data[n] = world.chars[cn].data[n - 1];
    }

    world.chars[cn].data[CHD_ENEMY1ST] = idx;

    return 1;
}

int npc_is_enemy(int cn, int co)
{
    int n, idx;

    idx = co | (Character(co).identity() << 16);

    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
        if (world.chars[cn].data[n] == idx) {
            return 1;
        }
    }

    return 0;
}

int npc_list_enemies(int npc, int cn)
{
    int none = 1;
    int n;
    int cv;

    Character(cn).log(2, "Enemies of %s:\n", world.chars[npc].name);
    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
        if ((cv = world.chars[npc].data[n] & 0xFFFF)) {
            Character(cn).log(2, "  %s\n", world.chars[cv].name);
            none = 0;
        }
    }
    if (none) {
        Character(cn).log(2, "-none-\n");
        return 0;
    }
    return 1;
}

int npc_remove_enemy(int npc, int enemy)
{
    int found = 0;
    int n;

    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
        if ((world.chars[npc].data[n] & 0xFFFF) == enemy) {
            found = 1;
        }
        if (found) {
            if (n < CHD_ENEMYZZZ) {
                world.chars[npc].data[n] = world.chars[npc].data[n + 1];
            } else {
                world.chars[npc].data[n] = 0;
            }
        }
    }
    return found;
}

/* say one of the NPC's canned response messages, with optional name. */
void npc_saytext_n(int npc, int n, char *name)
{
    if (world.chars[npc].flags & CF_SHUTUP) {
        return;
    }

    if (world.chars[npc].text[n][0]) {
        if (world.chars[npc].temp == CT_COMPANION) {
            if (world.chars[npc].data[CHD_TALKATIVE] == -10) {
                do_sayx(npc, world.chars[npc].text[n], name);
            }
        } else {
            do_sayx(npc, world.chars[npc].text[n], name);
        }
    }
}

// ***************************************
// *         Message Handlers            *
// ***************************************

int GenericBrain::gotattack(Character npc, Character attacker, int dam)
{
    int cn = npc.nr(), co = attacker.nr();
    int cc;

    world.chars[cn].data[NPD_NOSLEEP] = TICKS * 60;

    if (co && (world.chars[co].flags & CF_PLAYER) && world.chars[cn].alignment == 10000 &&
        (strcmp(world.chars[cn].name, "Peacekeeper") || world.chars[cn].a_hp < world.chars[cn].hp[5] * 500) &&
        world.chars[cn].data[NPD_GODCALL] < world.globals->ticker) {
        do_sayx(cn, "Skua! Protect the innocent! Send me a Peacekeeper!");
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        world.chars[cn].data[NPD_GODCALL] = world.globals->ticker + TICKS * 60 * 1;

        cc = Character::create(CT_PEACEKEEPER, 1).nr();
        world.chars[cc].temp = CT_COMPANION;
        world.chars[cc].data[CHD_GROUP] = 65536 + cn;     // set group
        world.chars[cc].data[NPD_HELPGROUP] = 65536 + cn; // protect all other members of this group

        /* make thrall harmless */
        world.chars[cc].data[NPD_FIGHTMODE] = 0;                                    // do not interfere in fights
        world.chars[cc].data[NPD_FRUST] = 0;                                        // no walking around
        world.chars[cc].data[NPD_ATTACKGROUP1ST] = 0;                               // don't attack anyone
        world.chars[cc].data[CHD_ENEMY1ST] = co | (Character(co).identity() << 16); // attacker is enemy
        world.chars[cc].data[CHD_MASTER] = cn;                                      // obey and protect enthraller
        world.chars[cc].data[NPD_DIEAT] = world.globals->ticker + 120 * TICKS;      // make her vanish after 2 minutes
        world.chars[cc].data[NPD_GODCALL] =
                world.globals->ticker +
                TICKS * 60 * 1; // and make sure thralled peacies don't summon more than one more

        strcpy(world.chars[cc].name, "Shadow of Peace");
        strcpy(world.chars[cc].reference, "Shadow of Peace");
        strcpy(world.chars[cc].description, "You see a Shadow of Peace.");

        if (!Character(cc).place_near(world.chars[co].x, world.chars[co].y)) {
            Character(cc).destroy_items();
            world.chars[cc].used = 0;
        }
    }

    if (world.chars[cn].alignment > 1000 && world.chars[cn].data[NPD_GODCALL] < world.globals->ticker &&
        world.chars[cn].a_mana < world.chars[cn].mana[5] * 333) {
        do_sayx(cn, "Skua! Help me!");
        world.chars[cn].data[NPD_GODCALL] = world.globals->ticker + TICKS * 60 * 2;
        world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    if (world.chars[cn].data[NPD_SHOUTCODE] &&
        world.chars[cn].a_hp <
                world.chars[cn].hp[5] * 666) // we're supposed to shout for help if attacked and HP below 2/3rd
    {
        if (world.chars[cn].data[NPD_SHOUTTIME] + TICKS * 60 < world.globals->ticker) // shout every 60 seconds
        {
            world.chars[cn].data[NPD_SHOUTPOS] = 0;
            world.chars[cn].data[NPD_SHOUTTIME] = world.globals->ticker;
            npc_saytext_n(cn, 4, world.chars[co].name);
            Character(cn).call_for_help(NT_SHOUT, cn, world.chars[cn].data[NPD_SHOUTCODE], world.chars[cn].x,
                                        world.chars[cn].y);
        }
    }

    if (!Character(cn).sees(Character(co))) // we have been attacked but cannot see the attacker
    {
        world.chars[cn].data[NPD_INVISATTACK] = world.globals->ticker + TICKS * 30;
        return 1;
    }

    // fight back when attacked - all NPCs do this:
    if (npc_add_enemy(cn, co, 1)) {
        npc_saytext_n(cn, 1, world.chars[co].name);
        chlog(cn, "Added %s to kill list for attacking me", world.chars[co].name);
    }

    return 1;
}

int GenericBrain::gothit(Character npc, Character attacker, int dam)
{
    int cn = npc.nr(), co = attacker.nr();
    if (gotattack(Character(cn), Character(co), dam)) {
        return 1;
    }

    return 0;
}

int GenericBrain::gotmiss(Character npc, Character attacker)
{
    int cn = npc.nr(), co = attacker.nr();
    if (gotattack(Character(cn), Character(co), 0)) {
        return 1;
    }
    return 0;
}

int GenericBrain::didhit(Character npc, Character victim, int dam)
{
    return 0;
}

int GenericBrain::didmiss(Character npc, Character victim)
{
    return 0;
}

int GenericBrain::killed(Character npc, Character killer, Character victim)
{
    int cn = npc.nr(), cc = killer.nr(), co = victim.nr();
    int n, idx;

    if (world.chars[cn].attack_cn == co) {
        world.chars[cn].attack_cn = 0;
    }
    world.chars[cn].data[NPD_ENEMYPOS] = world.chars[cn].data[NPD_ENEMYPOSTIME] =
            world.chars[cn].data[NPD_INVISATTACK] = 0;

    idx = co | (Character(co).identity() << 16);

    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) // remove enemy
    {
        if (world.chars[cn].data[n] == idx) {
            // add expansion checks and a handler for texts !!!
            if (cn == cc) {
                npc_saytext_n(cn, 0, world.chars[co].name);
            }
            world.chars[cn].data[n] = 0;
            return 1;
        }
    }

    return 0;
}

int GenericBrain::didkill(Character npc, Character victim)
{
    int cn = npc.nr(), co = victim.nr();
    if (killed(Character(cn), Character(cn), Character(co))) {
        return 1;
    }

    return 0;
}

int GenericBrain::gotexp(Character npc, int amount)
{
    return 0;
}

int GenericBrain::seekill(Character npc, Character killer, Character victim)
{
    int cn = npc.nr(), cc = killer.nr(), co = victim.nr();
    if (killed(Character(cn), Character(cc), Character(co))) {
        return 1;
    }

    return 0;
}

int GenericBrain::seeattack(Character npc, Character attacker, Character victim)
{
    int cn = npc.nr(), cc = attacker.nr(), co = victim.nr();
    int diff, ret, c2, c3;

    world.chars[cn].data[NPD_NOSLEEP] = TICKS * 60;

    if (!Character(cn).sees(Character(co))) {
        return 1; // processed it: we cannot see the defender, so ignore it
    }
    if (!Character(cn).sees(Character(cc))) {
        return 1; // processed it: we cannot see the attacker, so ignore it
    }
    if (world.chars[cn].data[NPD_FIGHTMODE]) // prevent fight mode
    {
        diff = (world.chars[cc].alignment - 50) - world.chars[co].alignment;
        if (diff <= 0) {
            if (world.chars[cn].data[NPD_FIGHTMODE] > 0) {
                ret = npc_add_enemy(cn, cc, 1);
                c2 = cc;
                c3 = co;
            } else {
                ret = npc_add_enemy(cn, co, 1);
                c2 = co;
                c3 = cc;
            }
        } else {
            if (world.chars[cn].data[NPD_FIGHTMODE] > 0) {
                ret = npc_add_enemy(cn, co, 1);
                c2 = co;
                c3 = cc;
            } else {
                ret = npc_add_enemy(cn, cc, 1);
                c2 = cc;
                c3 = co;
            }
        }
        if (ret) {
            npc_saytext_n(cn, 1, world.chars[c2].name);
            chlog(cn, "Added %s to kill list for attacking %s (prevent fight)", world.chars[c2].name,
                  world.chars[c3].name);
        }
        return 1;
    }

    if (world.chars[cn].data[NPD_PROTECTTEMP]) // protect char (by temp)
    {
        if (world.chars[co].temp == world.chars[cn].data[NPD_PROTECTTEMP]) {
            ret = npc_add_enemy(cn, cc, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[cc].name);
                chlog(cn, "Added %s to kill list for attacking %s (protect char)", world.chars[cc].name,
                      world.chars[co].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = co;
            }
        }
        if (world.chars[cc].temp == world.chars[cn].data[NPD_PROTECTTEMP]) {
            ret = npc_add_enemy(cn, co, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[co].name);
                chlog(cn, "Added %s to kill list for being attacked by %s (protect char)", world.chars[co].name,
                      world.chars[cc].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = cc;
            }
        }
    }

    if (world.chars[cn].data[CHD_MASTER]) // protect char (by nr)
    {
        if (co == world.chars[cn].data[CHD_MASTER]) {
            ret = npc_add_enemy(cn, cc, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[cc].name);
                chlog(cn, "Added %s to kill list for attacking %s (protect char)", world.chars[cc].name,
                      world.chars[co].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = co;
            }
        }
        if (cc == world.chars[cn].data[CHD_MASTER]) {
            ret = npc_add_enemy(cn, co, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[co].name);
                chlog(cn, "Added %s to kill list for being attacked by %s (protect char)", world.chars[co].name,
                      world.chars[cc].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = cc;
            }
        }
    }

    if (world.chars[cn].data[NPD_HELPGROUP]) // protect by group
    {
        if (world.chars[cn].data[NPD_HELPGROUP] == world.chars[co].data[CHD_GROUP]) {
            ret = npc_add_enemy(cn, cc, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[cc].name);
                chlog(cn, "Added %s to kill list for attacking %s (protect group)", world.chars[cc].name,
                      world.chars[co].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = co;
            }
        }
        if (world.chars[cn].data[NPD_HELPGROUP] == world.chars[cc].data[CHD_GROUP]) {
            ret = npc_add_enemy(cn, co, 1);
            if (ret) {
                npc_saytext_n(cn, 1, world.chars[co].name);
                chlog(cn, "Added %s to kill list for being attacked by %s (protect group)", world.chars[co].name,
                      world.chars[cc].name);
            }
            if (!world.chars[cn].data[NPD_FRIENDHURT]) {
                world.chars[cn].data[NPD_FRIENDHURT] = cc;
            }
        }
    }

    if (world.chars[co].temp == CT_COMPANION && world.chars[co].data[CHD_MASTER] == cn) // MY ghost companion
    {
        if (!world.chars[cn].data[NPD_FRIENDHURT]) {
            world.chars[cn].data[NPD_FRIENDHURT] = co;
        }
    }

    if (world.chars[cc].temp == CT_COMPANION && world.chars[cc].data[CHD_MASTER] == cn) // MY ghost companion
    {
        if (!world.chars[cn].data[NPD_FRIENDHURT]) {
            world.chars[cn].data[NPD_FRIENDHURT] = cc;
        }
    }

    return 0;
}

int GenericBrain::seehit(Character npc, Character attacker, Character victim)
{
    int cn = npc.nr(), cc = attacker.nr(), co = victim.nr();
    if (seeattack(Character(cn), Character(cc), Character(co))) {
        return 1;
    }
    if (see(Character(cn), Character(cc))) {
        return 1;
    }
    if (see(Character(cn), Character(co))) {
        return 1;
    }

    return 0;
}

int GenericBrain::seemiss(Character npc, Character attacker, Character victim)
{
    int cn = npc.nr(), cc = attacker.nr(), co = victim.nr();
    if (seeattack(Character(cn), Character(cc), Character(co))) {
        return 1;
    }
    if (see(Character(cn), Character(cc))) {
        return 1;
    }
    if (see(Character(cn), Character(co))) {
        return 1;
    }

    return 0;
}

int GenericBrain::give(Character npc, Character giver, int in, int money)
{
    int cn = npc.nr(), co = giver.nr();
    int nr, ar;

    if (world.chars[co].flags & (CF_PLAYER | CF_USURP)) {
        world.chars[cn].data[NPD_NOSLEEP] = TICKS * 60;
    } else if (!group_active(cn)) {
        return 0;
    }

    if (in && world.chars[cn].data[NPD_WANTITEM] == world.items[in].temp) {
        if (world.chars[cn].data[NPD_WANTITEM] == IT_BLACKCANDLE &&
            world.chars[cn].temp == CT_CANDLEGUARD) // hack for black candle
        {
            world.chars[co].data[CHD_CANDLES]++;

            Character(cn).release(Item(in));
            world.items[in].used = USE_EMPTY; // silently destroy the item.

            do_sayx(cn, "Ah, a black candle! Great work, %s! Now we will have peace for a while...",
                    world.chars[co].name);
            game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 1,
                                "The Cityguard is impressed by %s's deed.\n", world.chars[co].name);

        } else {
            do_sayx(cn, "Thank you %s. That's the %s I wanted.", world.chars[co].name, world.items[in].reference);
        }

        /* quest-requested items */
        if ((nr = world.chars[cn].data[NPD_TEACHSKILL]) != 0) {
            // hack for stun=bash and curse=surround:
            if (nr == SK_STUN && (world.chars[co].kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (world.chars[co].kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_SURROUND;
            }
            if (nr == SK_STUN && (world.chars[co].kindred & KIN_SEYAN_DU) && world.chars[co].skill[SK_STUN][0]) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (world.chars[co].kindred & KIN_SEYAN_DU) && world.chars[co].skill[SK_CURSE][0]) {
                nr = SK_SURROUND;
            }

            if (nr == SK_STUN && (world.chars[co].kindred & KIN_SEYAN_DU)) {
                do_sayx(cn, "Bring me the item again to learn Immunity, %s!", world.chars[co].name);
            }
            if (nr == SK_CURSE && (world.chars[co].kindred & KIN_SEYAN_DU)) {
                do_sayx(cn, "Bring me the item again to learn Surround Hit, %s!", world.chars[co].name);
            }
            // end hack
            do_sayx(cn, "Now I'll teach you %s.", skilltab[nr].name);
            if (world.chars[co].skill[nr][0]) {
                do_sayx(cn, "But you already know %s, %s!", skilltab[nr].name, world.chars[co].name);
                Character(cn).release(Item(in));
                Character(co).take(Item(in));
                Character(co).log(1, "%s did not accept the %s.\n", world.chars[cn].reference, world.items[in].name);
            } else {
                world.chars[co].skill[nr][0] = 1;
                Character(co).log(0, "You learned %s!\n", skilltab[nr].name);
                Character(co).update();
                if ((nr = world.chars[cn].data[NPD_TEACHEXP]) != 0) {
                    do_sayx(cn, "Now I'll teach you a bit about life, the world and everything, %s.",
                            world.chars[co].name);
                    Character(co).give_exp(nr, 0, -1);
                }
                Character(cn).release(Item(in));
                world.items[in].used = USE_EMPTY; // silently destroy the item.
            }
        }

        /* items with a return gift */
        if ((nr = world.chars[cn].data[NPD_GIVEITEM]) != 0) {
            do_sayx(cn, "Here is your %s in exchange.", world.item_templates[nr].reference);
            Character(cn).release(Item(in));
            world.items[in].used = USE_EMPTY;
            in = Item::create(nr).nr();
            Character(co).take(Item(in));
        }

        /* special for riddle givers */
        ar = world.chars[cn].data[NPD_KNOWAREA];
        if (IS_PLAYER(co) && (ar >= RIDDLE_MIN_AREA) && (ar <= RIDDLE_MAX_AREA)) {
            /* is this riddler asking someone else? */
            Character guesser = game().riddles.guesser(Character(cn));
            if (guesser && guesser.nr() != co) {
                do_sayx(cn, "I'm still riddling %s; please come back later!\n", guesser->name);
                Character(cn).release(Item(in));
                Character(co).take(Item(in));
                return 0;
            }

            /* ok to destroy the gift now */
            Character(co).release(Item(in));
            world.items[in].used = USE_EMPTY;
            /* Select and ask a riddle */
            game().riddles.pose(Character(cn), Character(co));
        }

    } else if (!in && money) {
        do_sayx(cn, "I don't take money from you!");
        world.chars[co].gold += money;
        world.chars[cn].gold -= money;
    } else {
        Character(cn).release(Item(in));
        Character(co).take(Item(in));
        Character(co).log(1, "%s did not accept the %s.\n", world.chars[cn].reference, world.items[in].name);
    }

    return 0;
}

int CityGuardSight::see(Character npc, Character other) const
{
    int cn = npc.nr(), co = other.nr(), flag = city;
    int n;

    if (world.chars[co].data[CHD_GROUP] == 27) // shout if enemy in sight (!)
    {
        if (world.chars[cn].data[NPD_SHOUTTIME] + TICKS * 180 < world.globals->ticker) // shout every 180 seconds
        {
            world.chars[cn].data[NPD_SHOUTPOS] = 0;
            world.chars[cn].data[NPD_SHOUTTIME] = world.globals->ticker;
            npc_saytext_n(cn, 4, world.chars[co].name);
            Character(cn).call_for_help(NT_SHOUT, cn, world.chars[cn].data[NPD_SHOUTCODE], world.chars[cn].x,
                                        world.chars[cn].y);

            // shout for players too
            for (n = 1; n < MAXCHARS; n++) {
                if ((world.chars[n].flags & (CF_PLAYER | CF_USURP)) && world.chars[n].used == USE_ACTIVE &&
                    !(world.chars[n].flags & CF_NOSHOUT)) {
                    if (flag) {
                        Character(n).log(3, "Cityguard: \"The monsters are approaching the city! Alert!\"\n");
                    } else {
                        Character(n).log(3, "Cityguard: \"The monsters are approaching the outpost! Alert!\"\n");
                    }
                }
            }
        }
    }

    return 0;
}

int is_potion(int in)
{
    static int potions[] = {101, 102, 127, 131, 135, 148, 224, 273, 274, 449};
    int tn, n;

    tn = world.items[in].temp;
    for (n = 0; n < (int)ARRAYSIZE(potions); n++) {
        if (tn == potions[n]) {
            return 1;
        }
    }
    return 0;
}

int is_scroll(int in)
{
    int tn;

    tn = world.items[in].temp;
    return ((tn >= 699) && (tn <= 716)) || ((tn >= 175) && (tn <= 178)) || ((tn >= 181) && (tn <= 189));
}

int is_unique(int in)
{
    static int unique[60] = {280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 525, 526,
                             527, 528, 529, 530, 531, 532, 533, 534, 535, 536, 537, 538, 539, 540, 541,
                             542, 543, 544, 545, 546, 547, 548, 549, 550, 551, 552, 553, 554, 555, 556,
                             572, 573, 574, 575, 576, 577, 578, 579, 580, 581, 582, 583, 584, 585, 586};
    int n;

    for (n = 0; n < 60; n++) {
        if (world.items[in].temp == unique[n]) {
            return 1;
        }
    }

    return 0;
}

int count_uniques(int cn)
{
    int n, in, cnt = 0;

    if (IS_BUILDING(cn)) {
        Character(cn).log(0, "Not in build mode.\n");
        return 0;
    }

    if ((in = world.chars[cn].citem) && !(in & 0x80000000) && is_unique(in)) {
        cnt++;
    }
    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) && is_unique(in)) {
            cnt++;
        }
    }
    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].worn[n]) && is_unique(in)) {
            cnt++;
        }
    }
    for (n = 0; n < 62; n++) {
        if ((in = world.chars[cn].depot[n]) && is_unique(in)) {
            cnt++;
        }
    }
    return cnt;
}

int GenericBrain::see(Character npc, Character other)
{
    int cn = npc.nr(), co = other.nr();
    int n, idx, indoor1, indoor2;
    int x1, x2, y1, y2, dist, ret, cnt;

    if (world.chars[co].flags & (CF_PLAYER | CF_USURP)) {
        world.chars[cn].data[NPD_NOSLEEP] = TICKS * 60;
    } else if (!group_active(cn)) {
        return 0;
    }

    if (!Character(cn).sees(Character(co))) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    /* CS, 000209: Check for Ghost Companion seeing his master */
    if (world.chars[cn].temp == CT_COMPANION && co == world.chars[cn].data[CHD_MASTER]) {
        // happy to see master, timeout reset
        world.chars[cn].data[NPD_NOSEEMASTER] = world.globals->ticker + COMPANION_TIMEOUT;
    }

    // special sub driver
    if (world.chars[cn].data[NPD_SPECIALSUB]) {
        const NpcSight *sight = npc_sight(world.chars[cn].data[NPD_SPECIALSUB]);

        ret = sight ? sight->see(Character(cn), Character(co)) : 0;
        if (ret) {
            return 1;
        }
    }

    if (world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_INDOORS) {
        indoor1 = 1;
    } else {
        indoor1 = 0;
    }
    if (world.map[world.chars[co].x + world.chars[co].y * MAPX].flags & MF_INDOORS) {
        indoor2 = 1;
    } else {
        indoor2 = 0;
    }

    // check if this is an enemy we added to our list earlier
    if (!world.chars[cn].attack_cn) // only attack him if we aren't fighting already
    {
        idx = co | (Character(co).identity() << 16);

        for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
            if (world.chars[cn].data[n] == idx) {
                world.chars[cn].attack_cn = co;
                world.chars[cn].goto_x = 0; // cancel goto (patrol)
                world.chars[cn].data[NPD_JOBPRIO] = 2;
                return 1;
            }
        }
    }

    // check if we need to attack him (by group)
    if (world.chars[cn].data[NPD_ATTACKGROUP1ST]) {
        for (n = NPD_ATTACKGROUP1ST; n <= NPD_ATTACKGROUPLAST; n++) {
            if (world.chars[cn].data[n] && world.chars[co].data[CHD_GROUP] == world.chars[cn].data[n]) {
                break;
            }
            if (world.chars[cn].data[n] == 65536 && (IS_PLAYER(co) || (world.chars[co].temp == CT_COMPANION))) {
                break;
            }
        }
        if (n == NPD_ATTACKGROUPLAST + 1) {
            if (world.chars[cn].data[NPD_KEYWORD] == 2 && world.chars[cn].data[NPD_ATTACKDIST]) // attack distance
            {
                dist = max(abs((world.chars[cn].data[NPD_RESTPOS] % MAPX) - world.chars[co].x),
                           abs((world.chars[cn].data[NPD_RESTPOS] / MAPX) - world.chars[co].y));
                if (dist > world.chars[cn].data[NPD_ATTACKDIST]) {
                    co = 0;
                }
            }
            if (co && npc_add_enemy(cn, co, 0)) {
                npc_saytext_n(cn, 1, world.chars[co].name);
                chlog(cn, "Added %s to kill list because he's not in my group", world.chars[co].name);
                return 1;
            }
        }
    }

    // attack with warning
    if (world.chars[cn].data[NPD_KEYWORD] == 1 && (world.chars[co].flags & (CF_PLAYER)) &&
        world.globals->ticker > world.chars[cn].data[NPD_STOPTIME] + TICKS * 120) {
        x1 = world.chars[co].x;
        x2 = world.chars[cn].data[NPD_RESTPOS] % MAPX;
        y1 = world.chars[co].y;
        y2 = world.chars[cn].data[NPD_RESTPOS] / MAPX;
        dist = abs(x1 - x2) + abs(y1 - y2);
        if (dist <= world.chars[cn].data[NPD_ATTACKDIST]) {
            if (npc_add_enemy(cn, co, 0)) {
                npc_saytext_n(cn, 1, world.chars[co].name);
                chlog(cn, "Added %s to kill list because he didn't say the password.", world.chars[co].name);
                return 1;
            }
        } else if (dist <= world.chars[cn].data[NPD_ATTACKDIST] * 2 &&
                   world.chars[cn].data[NPD_WARNTIME] + TICKS * 15 < world.globals->ticker) {
            npc_saytext_n(cn, 8, NULL);
            world.chars[cn].data[NPD_WARNTIME] = world.globals->ticker;
            return 1;
        }
    }

    // check if we need to talk to him
    if (!world.chars[cn].attack_cn && (world.chars[co].flags & (CF_PLAYER)) && world.chars[cn].data[NPD_TALK1ST] &&
        indoor1 == indoor2 && world.chars[cn].data[NPD_GREETTIME2] < world.globals->ticker) {
        for (n = NPD_TALK1ST; n <= NPD_TALKLAST; n++) {
            if (world.chars[cn].data[n] == co) {
                break;
            }
        }
        if (n == NPD_TALKLAST + 1) {
            if (strcmp(world.chars[cn].text[2], "#stunspec") == 0) {
                if ((world.chars[co].kindred & KIN_TEMPLAR) || (world.chars[co].kindred & KIN_ARCHTEMPLAR) ||
                    ((world.chars[co].kindred & KIN_SEYAN_DU) && world.chars[co].skill[SK_STUN][0])) {
                    do_sayx(cn,
                            "Hello, %s. I'll teach you Immunity, if you bring me the potion from the Skeleton Lord.",
                            world.chars[co].name);
                } else {
                    do_sayx(cn, "Hello, %s. I'll teach you Stun, if you bring me the potion from the Skeleton Lord.",
                            world.chars[co].name);
                }
            } else if (strcmp(world.chars[cn].text[2], "#cursespec") == 0) {
                if ((world.chars[co].kindred & KIN_TEMPLAR) || (world.chars[co].kindred & KIN_ARCHTEMPLAR) ||
                    ((world.chars[co].kindred & KIN_SEYAN_DU) && world.chars[co].skill[SK_STUN][0])) {
                    do_sayx(cn, "Hi, %s. Bring me a Potion of Life and I'll teach you Surround Hit.",
                            world.chars[co].name);
                } else {
                    do_sayx(cn, "Hi, %s. Bring me a Potion of Life and I'll teach you Curse.", world.chars[co].name);
                }
            } else {
                // here is message filter, if talking NPC is priest and player char is PURPLE we greet him
                if ((world.chars[cn].temp == CT_PRIEST) &&
                    (world.chars[co].kindred & KIN_PURPLE)) // priest template is 180
                {
                    do_sayx(cn, "Greetings, %s!", world.chars[co].name);
                } else // if it is not priest or player is not purple we do nothing, NPC will talk as usual
                {
                    npc_saytext_n(cn, 2, world.chars[co].name);
                }
            }

            world.chars[cn].data[NPD_TALK1ST + 3] = world.chars[cn].data[NPD_TALK1ST + 2];
            world.chars[cn].data[NPD_TALK1ST + 2] = world.chars[cn].data[NPD_TALK1ST + 1];
            world.chars[cn].data[NPD_TALK1ST + 1] = world.chars[cn].data[NPD_TALK1ST];
            world.chars[cn].data[NPD_TALK1ST] = co;
            world.chars[cn].data[NPD_GREETTIME2] = world.globals->ticker + TICKS * 30;

            if (world.chars[cn].data[NPD_SPECIALSUB] == NSS_UNIQUEWARN) // special proc for unique warning
            {
                cnt = count_uniques(co);

                if (cnt == 1) {
                    do_sayx(cn, "I see you have a sword dedicated to the gods. Make good use of it, %s.\n",
                            world.chars[co].name);
                } else if (cnt > 1) {
                    do_sayx(cn,
                            "I see you have several swords dedicated to the gods. They will get angry if you keep more "
                            "than one, %s.\n",
                            world.chars[co].name);
                }
            }
        }
    }
    return 0;
}

int GenericBrain::died(Character npc, Character killer)
{
    int cn = npc.nr(), co = killer.nr();
    if (world.chars[cn].data[NPD_DEATHTALK] && co) {
        if (RANDOM(100) < world.chars[cn].data[NPD_DEATHTALK]) {
            npc_saytext_n(cn, 3, world.chars[co].name);
        }
        return 1;
    }
    return 0;
}

int GenericBrain::shout(Character npc, Character shouter, int code, int x, int y)
{
    int cn = npc.nr(), co = shouter.nr();
    if (world.chars[cn].data[NPD_HELPCODE] &&
        world.chars[cn].data[NPD_HELPCODE] == code) // someone called help. If it's our code, we come to the rescue
    {
        world.chars[cn].data[NPD_NOSLEEP] = TICKS * 60;
        world.chars[cn].data[NPD_SHOUTPOS] = x + y * MAPX;
        world.chars[cn].data[NPD_SHOUTTIME] = world.globals->ticker;
        npc_saytext_n(cn, 5, world.chars[co].name);

        // cancel current long-term actions:
        world.chars[cn].goto_x = 0;
        world.chars[cn].misc_action = 0;

        return 1;
    }

    return 0;
}

int GenericBrain::hitme(Character npc, Character other)
{
    int cn = npc.nr(), co = other.nr();
    if (!Character(cn).sees(Character(co))) {
        return 1;
    }

    if (world.chars[cn].data[NPD_SPECIALSUB] == NSS_FLAME ||
        world.chars[cn].data[NPD_SPECIALSUB] == NSS_SHIVA) // generic or shiva
    {
        if (npc_add_enemy(cn, co, 1)) {
            npc_saytext_n(cn, 1, world.chars[co].name);
            chlog(cn, "Added %s to kill list for stepping on trap", world.chars[co].name);
            return 1;
        }
    }
    return 0;
}

int GenericBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    int cn = npc.nr();

    switch (type) {
    case NT_GOTHIT:
        return gothit(npc, Character(dat1), dat2);
    case NT_GOTMISS:
        return gotmiss(npc, Character(dat1));
    case NT_DIDHIT:
        return didhit(npc, Character(dat1), dat2);
    case NT_DIDMISS:
        return didmiss(npc, Character(dat1));
    case NT_DIDKILL:
        return didkill(npc, Character(dat1));
    case NT_GOTEXP:
        return gotexp(npc, dat1);
    case NT_SEEKILL:
        return seekill(npc, Character(dat1), Character(dat2));
    case NT_SEEHIT:
        return seehit(npc, Character(dat1), Character(dat2));
    case NT_SEEMISS:
        return seemiss(npc, Character(dat1), Character(dat2));
    case NT_GIVE:
        return give(npc, Character(dat1), dat2, dat3);
    case NT_SEE:
        return see(npc, Character(dat1));
    case NT_DIED:
        return died(npc, Character(dat1));
    case NT_SHOUT:
        return shout(npc, Character(dat1), dat2, dat3, dat4);
    case NT_HITME:
        return hitme(npc, Character(dat1));
    default:
        xlog("Unknown NPC message for %d (%s): %d", cn, world.chars[cn].name, type);
        return 0;
    }
}

// ********************************
// *       High Prio Driver       *
// ********************************

int get_spellcost(int cn, int spell)
{
    switch (spell) {
    case SK_BLAST:
        return world.chars[cn].skill[SK_BLAST][5] / 5;
    case SK_IDENT:
        return 50;
    case SK_CURSE:
        return 35;
    case SK_BLESS:
        return 35;
    case SK_ENHANCE:
        return 15;
    case SK_PROTECT:
        return 15;
    case SK_LIGHT:
        return 5;
    case SK_STUN:
        return 20;
    case SK_HEAL:
        return 25;
    case SK_GHOST:
        return 45;
    case SK_MSHIELD:
        return 25;
    case SK_RECALL:
        return 15;
    default:
        return 9999;
    }
}

int spellflag(int spell)
{
    switch (spell) {
    case SK_LIGHT:
        return SP_LIGHT;
    case SK_PROTECT:
        return SP_PROTECT;
    case SK_ENHANCE:
        return SP_ENHANCE;
    case SK_BLESS:
        return SP_BLESS;
    case SK_HEAL:
        return SP_HEAL;
    case SK_CURSE:
        return SP_CURSE;
    case SK_STUN:
        return SP_STUN;
    case SK_DISPEL:
        return SP_DISPEL;
    default:
        return 0;
    }
}

int npc_try_spell(int cn, int co, int spell)
{
    int mana, n, in, tmp;

    if (world.chars[cn].flags & CF_NOMAGIC) {
        return 0;
    }
    if (world.chars[co].used != USE_ACTIVE) {
        return 0;
    }
    if (world.chars[co].flags & CF_BODY) {
        return 0;
    }

    if (!world.chars[cn].skill[spell][0]) // we don't know this spell
    {
        return 0;
    }

    if (world.chars[co].flags & CF_STONED) {
        return 0; // he's stoned, dont spell him
    }
    // dont blast if enemies armor is too strong
    if (spell == SK_BLAST && world.chars[cn].skill[SK_BLAST][5] - world.chars[co].armor < 10) {
        return 0;
    }

    // dont curse if chances of success are bad
    if (spell == SK_CURSE &&
        10 * world.chars[cn].skill[SK_CURSE][5] / max(1, world.chars[co].skill[SK_RESIST][5]) < 7) {
        return 0;
    }

    // dont stun if chances of success are bad
    if (spell == SK_STUN && 10 * world.chars[cn].skill[SK_STUN][5] / max(1, world.chars[co].skill[SK_RESIST][5]) < 5) {
        return 0;
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) && world.items[in].temp == SK_BLAST) {
            break;
        }
    }
    if (n < 20) {
        return 0;
    }

    mana = world.chars[cn].a_mana / 1000;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].spell[n]) != 0) {
            if (world.items[in].temp == spell &&
                world.items[in].power + 10 >= (unsigned int)spell_immunity(world.chars[cn].skill[spell][5],
                                                                           world.chars[co].skill[SK_IMMUN][5]) &&
                world.items[in].active > world.items[in].duration / 2) {
                break;
            }
        }
    }

    if (n == 20) {
        tmp = spellflag(spell);
        if (mana >= get_spellcost(cn, spell) && !(world.chars[co].data[CHD_QUEUEDSPELLS] & tmp)) {
            world.chars[cn].skill_nr = spell;
            world.chars[cn].skill_target1 = co;
            world.chars[co].data[CHD_QUEUEDSPELLS] |= tmp;
            fx_add_effect(FX_UNQUEUESPELL, 8, co, tmp, 0);
            return 1;
        }
    }

    return 0;
}

int GenericBrain::can_spell(Character caster, Character target, int spell)
{
    int cn = caster.nr(), co = target.nr();
    if (world.chars[cn].a_mana / 1000 < get_spellcost(cn, spell)) {
        return 0;
    }
    if (world.chars[cn].skill[spell][0] == 0) {
        return 0;
    }
    if (world.chars[co].skill[spell][5] > world.chars[cn].skill[spell][5]) {
        return 0;
    }

    return 1;
}

int GenericBrain::quaff_potion(Character npc, int itemp, int stemp)
{
    int cn = npc.nr();
    int n, in;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) && world.items[in].temp == stemp) {
            return 0; // potion already active
        }
    }
    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) && world.items[in].temp == itemp) {
            break; // find potion
        }
    }
    if (n == 40) {
        return 0; // no potion :(
    }
    game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 1, "The %s uses a %s.\n",
                        world.chars[cn].name, world.items[in].name);

    Item(in).use(Character(cn), true);

    return 1;
}

void die_companion(int cn)
{
    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    Character(cn).destroy_items();
    world.chars[cn].gold = 0;
    Character(cn).die(Character());
}

/* a panic (attacked by someone invisible) ends */
void GenericBrain::end_panic(Character npc)
{
    int cn = npc.nr();

    // reset panic mode if expired
    if (world.chars[cn].data[NPD_INVISATTACK] < world.globals->ticker) {
        world.chars[cn].data[NPD_INVISATTACK] = 0;
    }
}

/* a summoned NPC (NPD_DIEAT) vanishes at its time */
int GenericBrain::self_destruct(Character npc)
{
    int cn = npc.nr();

    // self destruct
    if (world.chars[cn].data[NPD_DIEAT]) {
        if (world.chars[cn].data[NPD_DIEAT] <
            TICKS * 60 * 15) // values less than 15 minutes mean it's a value set from the administration
        {                    // interface and shall wait that long...
            world.chars[cn].data[NPD_DIEAT] += world.globals->ticker;
        }

        if (world.chars[cn].data[NPD_DIEAT] < world.globals->ticker) {
            do_sayx(cn, "Free!");
            Character(cn).destroy_items();
            game().map.remove(Character(cn));
            world.chars[cn].used = USE_EMPTY;
            Character(cn).forget_as_enemy();
            return 1;
        }
    }

    return 0;
}

/* a ghost companion dies with a wrong master, or when its master neglects it */
int GenericBrain::companion_timeout(Character npc)
{
    int cn = npc.nr();
    int co;

    // Count down master-no-see timer for player ghost companions
    if (world.chars[cn].temp == CT_COMPANION && world.chars[cn].data[NPD_DIEAT] == 0) {
        co = world.chars[cn].data[CHD_MASTER];                             // master
        if (!IS_SANECHAR(co) || world.chars[co].data[CHD_COMPANION] != cn) // mismatch
        {
            chlog(cn, "killed for bad master(%d)", co);
            die_companion(cn);
            return 1;
        }
        if (world.globals->ticker > world.chars[cn].data[NPD_NOSEEMASTER]) {
            world.chars[co].luck--;
            chlog(cn, "Self-destructed because of neglect by %s", world.chars[co].name);
            die_companion(cn);
            return 1;
        }
    }

    return 0;
}

/* heal ourselves when hurt */
int GenericBrain::heal_self(Character npc)
{
    int cn = npc.nr();

    // heal us if we're hurt
    if (world.chars[cn].a_hp < world.chars[cn].hp[5] * 600) {
        if (npc_try_spell(cn, cn, SK_HEAL)) {
            return 1;
        }
    }

    return 0;
}

/* a garbage collector donates or destroys what it picked up */
void GenericBrain::dispose_garbage(Character npc)
{
    int cn = npc.nr();
    int in;

    // donate/destroy citem if that's our job
    if ((in = world.chars[cn].citem) != 0 && world.chars[cn].data[NPD_GARBAGE]) {
        if (world.items[in].damage_state || (world.items[in].flags & IF_SHOPDESTROY) ||
            !(world.items[in].flags & IF_DONATE)) {
            world.items[in].used = USE_EMPTY;
            world.chars[cn].citem = 0;
        } else {
            world.items[in].current_age[0] = 0;
            world.items[in].current_age[1] = 0;
            world.items[in].current_damage = 0;
            god_donate_item(in, world.chars[cn].data[NPD_GARBAGE]);
            world.chars[cn].citem = 0;
        }
    }

    if ((in = world.chars[cn].item[39]) != 0 && world.chars[cn].data[NPD_GARBAGE]) {
        if (world.items[in].damage_state || (world.items[in].flags & IF_SHOPDESTROY) ||
            !(world.items[in].flags & IF_DONATE)) {
            world.items[in].used = USE_EMPTY;
            world.chars[cn].citem = 0;
        } else {
            world.items[in].current_age[0] = 0;
            world.items[in].current_age[1] = 0;
            world.items[in].current_damage = 0;
            god_donate_item(in, world.chars[cn].data[NPD_GARBAGE]);
            world.chars[cn].item[39] = 0;
        }
    }
}

/* with mana to spare, keep our own spells up */
int GenericBrain::spells_on_self(Character npc)
{
    int cn = npc.nr();

    // generic spell management
    if (world.chars[cn].a_mana > world.chars[cn].mana[5] * 850 && world.chars[cn].skill[SK_MEDIT][0]) {
        if (world.chars[cn].a_mana > 75000 && npc_try_spell(cn, cn, SK_BLESS)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_PROTECT)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_MSHIELD)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_ENHANCE)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_BLESS)) {
            return 1;
        }
    }

    return 0;
}

/* walk, run or sprint by how important the job is */
void GenericBrain::set_pace(Character npc)
{
    int cn = npc.nr();

    // generic endurance management
    if (world.chars[cn].data[NPD_JOBPRIO] > 1 && world.chars[cn].a_end > 10000) {
        if (world.chars[cn].mode != 2) {
            world.chars[cn].mode = 2;
            Character(cn).update();
        }
    } else if (world.chars[cn].data[NPD_JOBPRIO] == 1 && world.chars[cn].a_end > 10000) {
        if (world.chars[cn].mode != 1) {
            world.chars[cn].mode = 1;
            Character(cn).update();
        }
    } else if (world.chars[cn].mode != 0) {
        world.chars[cn].mode = 0;
        Character(cn).update();
    }
}

/* light up the dark */
int GenericBrain::make_light(Character npc)
{
    int cn = npc.nr();

    // create light
    if (world.chars[cn].data[NPD_MAKELIGHT] > world.chars[cn].data[NPD_JOBPRIO] &&
        Tile::at(world.chars[cn].x, world.chars[cn].y).daylight() < 20 &&
        world.map[world.chars[cn].x + world.chars[cn].y * MAPX].light < 20) {
        if (npc_try_spell(cn, cn, SK_LIGHT)) {
            return 1;
        }
    }

    return 0;
}

/* heal our master */
int GenericBrain::protect_master(Character npc)
{
    int cn = npc.nr();
    int co;

    // make sure protected character survives
    if ((co = world.chars[cn].data[CHD_MASTER]) != 0) {
        if (world.chars[co].a_hp < world.chars[co].hp[5] * 600) // he's hurt
        {
            if (npc_try_spell(cn, co, SK_HEAL)) {
                return 1;
            }
        }
    }

    return 0;
}

/* help a friend under attack by magic */
int GenericBrain::help_friend(Character npc)
{
    int cn = npc.nr();
    int co, cc;

    // help friend
    if ((co = world.chars[cn].data[NPD_FRIENDHURT]) != 0) {
        cc = world.chars[co].attack_cn;

        // bless us first if we have enough mana - makes spells more powerful
        if (world.chars[cn].a_mana >
            get_spellcost(cn, SK_BLESS) * 2 + get_spellcost(cn, SK_PROTECT) + get_spellcost(cn, SK_ENHANCE)) {
            if (npc_try_spell(cn, cn, SK_BLESS)) {
                return 1;
            }
        }

        if (world.chars[co].a_hp < world.chars[co].hp[5] * 600) // he's hurt
        {
            if (npc_try_spell(cn, co, SK_HEAL)) {
                return 1;
            }
        }

        if (!can_spell(Character(co), Character(cn), SK_PROTECT) && npc_try_spell(cn, co, SK_PROTECT)) {
            return 1;
        }
        if (!can_spell(Character(co), Character(cn), SK_ENHANCE) && npc_try_spell(cn, co, SK_ENHANCE)) {
            return 1;
        }
        if (!can_spell(Character(co), Character(cn), SK_BLESS) && npc_try_spell(cn, co, SK_BLESS)) {
            return 1;
        }

        // blast his enemy if our friend is losing and his enemy is our enemy as well
        if (cc && world.chars[co].a_hp < world.chars[co].hp[5] * 650 && npc_is_enemy(cn, cc)) {
            if (npc_try_spell(cn, cc, SK_BLAST)) {
                return 1;
            }
        }
        world.chars[cn].data[NPD_FRIENDHURT] = 0;
    }

    return 0;
}

/* potions and spells in a fight */
int GenericBrain::fight_magic(Character npc)
{
    int cn = npc.nr();
    int co;

    // generic fight-magic managemant
    if ((co = world.chars[cn].attack_cn) != 0 || world.chars[cn].data[NPD_INVISATTACK]) // we're fighting
    {
        if (quaff_potion(Character(cn), IT_GREENLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use greenling pot if available
        }
        if (quaff_potion(Character(cn), IT_RATLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use ratling pot if available
        }
        if (co && (world.chars[cn].a_hp < world.chars[cn].hp[5] * 600 || !RANDOM(10))) // we're losing
        {
            if (npc_try_spell(cn, co, SK_BLAST)) {
                return 1;
            }
        }

        if (co && world.globals->ticker > world.chars[cn].data[NPD_STUNTIME] && npc_try_spell(cn, co, SK_STUN)) {
            world.chars[cn].data[NPD_STUNTIME] = world.globals->ticker + world.chars[cn].skill[SK_STUN][5] + 18 * 8;
            return 1;
        }
        if (world.chars[cn].a_mana > 75000 && npc_try_spell(cn, cn, SK_BLESS)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_PROTECT)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_MSHIELD)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_ENHANCE)) {
            return 1;
        }
        if (npc_try_spell(cn, cn, SK_BLESS)) {
            return 1;
        }
        if (co && npc_try_spell(cn, co, SK_CURSE)) {
            return 1;
        }
        if (co && world.globals->ticker > world.chars[cn].data[NPD_GHOSTTIME] + TICKS * 10 &&
            npc_try_spell(cn, co, SK_GHOST)) {
            world.chars[cn].data[NPD_GHOSTTIME] = world.globals->ticker;
            return 1;
        }

        if (co && world.chars[co].armor + 5 > world.chars[cn].weapon) // blast always if we cannot hurt him otherwise
        {
            if (npc_try_spell(cn, co, SK_BLAST)) {
                return 1;
            }
        }
    }

    return 0;
}

/* attacked by someone invisible: walk somewhere */
int GenericBrain::panic_walk(Character npc)
{
    int cn = npc.nr();

    // did we panic?
    if (world.chars[cn].data[NPD_INVISATTACK] && !world.chars[cn].attack_cn && !world.chars[cn].goto_x) {
        world.chars[cn].goto_x = world.chars[cn].x + 5 - RANDOM(10);
        world.chars[cn].goto_y = world.chars[cn].y + 5 - RANDOM(10);
        return 1;
    }

    return 0;
}

/* follow whom we protect */
int GenericBrain::follow(Character npc)
{
    int cn = npc.nr();
    int co;

    // are we on protect and want to follow our master?
    if (!world.chars[cn].attack_cn && (co = world.chars[cn].data[NPD_FOLLOW]) != 0 &&
        follow_driver(cn, world.chars[cn].data[NPD_FOLLOW])) {
        if (abs(world.chars[cn].x - world.chars[co].y) + abs(world.chars[cn].y - world.chars[co].y) > 6) {
            world.chars[cn].data[NPD_JOBPRIO] = 2;
        } else {
            world.chars[cn].data[NPD_JOBPRIO] = 1;
        }
        return 1;
    }

    return 0;
}

/* lights to turn on or off by daylight, garbage to pick up, graves to put flowers on */
int GenericBrain::look_around(Character npc)
{
    int cn = npc.nr();
    int x, y, in, indoor1, indoor2, in2;

    if (!world.chars[cn].data[NPD_DAYLIGHT] && !world.chars[cn].data[NPD_GARBAGE]) {
        return 0; // don't scan if we don't use the information anyway
    }
    // save some work. you need to check here if no other work needs to be done!
    if (world.chars[cn].data[NPD_DAYLIGHT] && world.chars[cn].misc_action == DR_USE) {
        return 0;
    }
    if (world.chars[cn].data[NPD_GARBAGE] && world.chars[cn].misc_action == DR_PICKUP) {
        return 0;
    }
    if (world.chars[cn].data[NPD_GARBAGE] && world.chars[cn].misc_action == DR_USE) {
        return 0;
    }

    if (world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_INDOORS) {
        indoor1 = 1;
    } else {
        indoor1 = 0;
    }

    for (y = max(world.chars[cn].y - 8, 1); y < min(world.chars[cn].y + 8, MAPY - 1); y++) {
        for (x = max(world.chars[cn].x - 8, 1); x < min(world.chars[cn].x + 8, MAPX - 1); x++) {
            if ((in = world.map[x + y * MAPX].it) != 0) {
                if (world.map[x + y * MAPX].flags & MF_INDOORS) {
                    indoor2 = 1;
                } else {
                    indoor2 = 0;
                }

                if (world.items[in].temp == world.chars[cn].data[NPD_DAYLIGHT]) {
                    if (!world.items[in].active && (world.globals->dlight < 200 || indoor2)) {
                        world.chars[cn].misc_action = DR_USE;
                        world.chars[cn].misc_target1 = x;
                        world.chars[cn].misc_target2 = y;
                        world.chars[cn].goto_x = 0; // cancel goto, which stems probably from patrol
                        world.chars[cn].data[NPD_JOBPRIO] = 1;
                        return 1;
                    }

                    if (world.items[in].active && world.globals->dlight > 200 && !indoor2) {
                        world.chars[cn].misc_action = DR_USE;
                        world.chars[cn].misc_target1 = x;
                        world.chars[cn].misc_target2 = y;
                        world.chars[cn].goto_x = 0; // cancel goto, which stems probably from patrol
                        world.chars[cn].data[NPD_JOBPRIO] = 1;
                        return 1;
                    }
                }
                if (world.chars[cn].data[NPD_GARBAGE] && indoor1 == indoor2 && (world.items[in].flags & IF_TAKE) &&
                    game().visibility.can_go(world.chars[cn].x, world.chars[cn].y, world.items[in].x,
                                             world.items[in].y) &&
                    Character(cn).sees(Item(in)) && world.items[in].temp != IT_REDFLOWER) {
                    world.chars[cn].misc_action = DR_PICKUP;
                    world.chars[cn].misc_target1 = x;
                    world.chars[cn].misc_target2 = y;
                    world.chars[cn].goto_x = 0;
                    world.chars[cn].data[NPD_JOBPRIO] = 1;
                    return 1;
                }
                if (world.chars[cn].data[NPD_GARBAGE] && indoor1 == indoor2 && (world.items[in].driver == IDR_TOMB) &&
                    game().visibility.can_go(world.chars[cn].x, world.chars[cn].y, world.items[in].x,
                                             world.items[in].y) &&
                    Character(cn).sees(Item(in))) {
                    if (Tile(x + y * MAPX + 1).can_enter() && !world.map[x + y * MAPX + 1].it) {
                        in2 = Item::create(IT_REDFLOWER).nr();
                        world.items[in2].carried = cn;
                        world.chars[cn].citem = in2;

                        world.chars[cn].misc_action = DR_DROP;
                        world.chars[cn].misc_target1 = x + 1;
                        world.chars[cn].misc_target2 = y;
                        world.chars[cn].goto_x = 0;
                        world.chars[cn].data[NPD_JOBPRIO] = 1;
                        return 1;
                    }
                }
            }
        }
    }

    return 0;
}

/* every tick: the first step that chooses something to do ends the
   search (1); otherwise the low driver or the actions take over */
int GenericBrain::high(Character npc) const
{
    end_panic(npc);
    if (self_destruct(npc)) {
        return 1;
    }
    if (companion_timeout(npc)) {
        return 1;
    }
    game().riddles.count_down(npc); // riddle givers

    if (heal_self(npc)) {
        return 1;
    }
    dispose_garbage(npc);
    if (spells_on_self(npc)) {
        return 1;
    }
    set_pace(npc);
    if (make_light(npc)) {
        return 1;
    }
    if (protect_master(npc)) {
        return 1;
    }
    if (help_friend(npc)) {
        return 1;
    }
    if (fight_magic(npc)) {
        return 1;
    }
    if (panic_walk(npc)) {
        return 1;
    }
    if (follow(npc)) {
        return 1;
    }
    return look_around(npc);
}

// ********************************
// *        Low Prio Driver       *
// ********************************

int GenericBrain::relight_candle(Character npc, int in)
{
    int cn = npc.nr();
    if (world.globals->mdtime > 2000) {
        return 0;
    }
    if (world.chars[cn].data[0] >= world.globals->mdday) {
        return 0;
    }

    chlog(cn, "Created new candle, time=%d, day=%d, last day=%d", world.globals->mdtime, world.globals->mdday,
          world.chars[cn].data[0]);

    world.chars[cn].data[0] = world.globals->mdday + 9;

    world.items[in].active = 0;
    if (world.items[in].light[0] != world.items[in].light[1] && world.items[in].x > 0) {
        game().map.add_light(world.items[in].x, world.items[in].y, world.items[in].light[0] - world.items[in].light[1]);
    }

    fx_add_effect(FX_GOODMAGIC, 0, world.items[in].x, world.items[in].y, 0);
    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    do_sayx(cn, "Shirak ishagur gorweran dulak!");

    world.chars[cn].a_mana -= 800 * 1000;

    return 1;
}

// grave looting and friends

// does not check correctly for two-handed weapons
int GenericBrain::fits_placement(int in, int n)
{
    switch (n) {
    case WN_HEAD:
        if (!(world.items[in].placement & PL_HEAD)) {
            return 0;
        } else {
            break;
        }
    case WN_NECK:
        if (!(world.items[in].placement & PL_NECK)) {
            return 0;
        } else {
            break;
        }
    case WN_BODY:
        if (!(world.items[in].placement & PL_BODY)) {
            return 0;
        } else {
            break;
        }
    case WN_ARMS:
        if (!(world.items[in].placement & PL_ARMS)) {
            return 0;
        } else {
            break;
        }
    case WN_BELT:
        if (!(world.items[in].placement & PL_BELT)) {
            return 0;
        } else {
            break;
        }
    case WN_LEGS:
        if (!(world.items[in].placement & PL_LEGS)) {
            return 0;
        } else {
            break;
        }
    case WN_FEET:
        if (!(world.items[in].placement & PL_FEET)) {
            return 0;
        } else {
            break;
        }
    case WN_LHAND:
        if (!(world.items[in].placement & PL_SHIELD)) {
            return 0;
        } else {
            break;
        }
    case WN_RHAND:
        if (!(world.items[in].placement & PL_WEAPON)) {
            return 0;
        } else {
            break;
        }
    case WN_CLOAK:
        if (!(world.items[in].placement & PL_CLOAK)) {
            return 0;
        } else {
            break;
        }
    case WN_RRING:
    case WN_LRING:
        if (!(world.items[in].placement & PL_RING)) {
            return 0;
        } else {
            break;
        }
    default:
        return 0;
    }

    return 1;
}

int GenericBrain::can_wear(Character npc, int in)
{
    int cn = npc.nr();
    int m;

    if (in & 0x80000000) {
        return 0;
    }

    for (m = 0; m < 5; m++) {
        if (world.items[in].attrib[m][2] > world.chars[cn].attrib[m][0]) {
            return 0;
        }
    }

    for (m = 0; m < 50; m++) {
        if (world.items[in].skill[m][2] > world.chars[cn].skill[m][0]) {
            return 0;
        }
    }

    if (world.items[in].hp[2] > world.chars[cn].hp[0]) {
        return 0;
    }

    if (world.items[in].end[2] > world.chars[cn].end[0]) {
        return 0;
    }

    if (world.items[in].mana[2] > world.chars[cn].mana[0]) {
        return 0;
    }

    return 1;
}

int GenericBrain::item_value(int in)
{
    int score = 0, n;

    // the attribute bonuses (the original looped to 50, reading past attrib
    // into the item's hp/end/mana/skill fields; fixed 2026-11-24)
    for (n = 0; n < 5; n++) {
        score += world.items[in].attrib[n][0] * 5;
    }

    score += world.items[in].value / 10;

    score += world.items[in].weapon[0] * 50;
    score += world.items[in].armor[0] * 50;

    score -= world.items[in].damage_state;

    return score;
}

int GenericBrain::want_item(Character npc, int in)
{
    int cn = npc.nr();
    if (world.chars[cn].item[38]) {
        return 0; // hack: dont take more stuff if inventory is almost full
    }
    if (world.chars[cn].citem) {
        chlog(cn, "have %s in citem", world.items[in].name);
        if (Character(cn).store_held() == -1) {
            world.items[world.chars[cn].citem].used = USE_EMPTY;
            world.chars[cn].citem = 0;
        }
    }

    if (world.items[in].temp == IT_GREENLINGESSENCE || world.items[in].temp == IT_RATLINGESSENCE) {
        world.chars[cn].citem = in;
        world.items[in].carried = cn;
        Character(cn).store_held();
        return 1;
    }

    return 0;
}

int GenericBrain::equip_item(Character npc, int in)
{
    int cn = npc.nr();
    int n;

    if (world.chars[cn].citem) {
        chlog(cn, "have %s in citem", world.items[in].name);
        if (Character(cn).store_held() == -1) {
            world.items[world.chars[cn].citem].used = USE_EMPTY;
            world.chars[cn].citem = 0;
        }
    }

    for (n = 0; n < 20; n++) {
        if (!world.chars[cn].worn[n] || item_value(in) > item_value(world.chars[cn].worn[n])) {
            if (fits_placement(in, n)) {
                if (can_wear(Character(cn), in)) {
                    chlog(cn, "now wearing %s", world.items[in].name);

                    // remove old item if any
                    if (world.chars[cn].worn[n]) {
                        chlog(cn, "storing item");
                        world.chars[cn].citem = world.chars[cn].worn[n];
                        if (Character(cn).store_held() == -1) {
                            return 0; // stop looting if our backpack is full
                        }
                    }

                    world.chars[cn].worn[n] = in;
                    world.items[in].carried = cn;

                    Character(cn).update();
                    return 1;
                }
            }
        }
    }

    return 0;
}

int GenericBrain::loot_grave(Character npc, int in)
{
    int cn = npc.nr();
    int co, n;

    if (abs(world.chars[cn].x - world.items[in].x) + abs(world.chars[cn].y - world.items[in].y) > 1 ||
        drv_dcoor2dir(world.items[in].x - world.chars[cn].x, world.items[in].y - world.chars[cn].y) !=
                world.chars[cn].dir) {
        world.chars[cn].misc_action = DR_USE;
        world.chars[cn].misc_target1 = world.items[in].x;
        world.chars[cn].misc_target2 = world.items[in].y;
        return 1;
    }

    co = world.items[in].data[IDD_TOMB_BODY];

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].worn[n])) {
            if (equip_item(Character(cn), in)) {
                chlog(cn, "got %s from %s's grave", world.items[in].name, world.chars[co].name);
                world.chars[co].worn[n] = 0;
                return 1;
            }
        }
    }
    for (n = 0; n < 40; n++) {
        if ((in = world.chars[co].item[n])) {
            if (equip_item(Character(cn), in)) {
                chlog(cn, "got %s from %s's grave", world.items[in].name, world.chars[co].name);
                world.chars[co].item[n] = 0;
                return 1;
            }
            if (want_item(Character(cn), in)) {
                chlog(cn, "got %s from %s's grave", world.items[in].name, world.chars[co].name);
                world.chars[co].item[n] = 0;
                return 1;
            }
        }
    }

    if (world.chars[co].gold) {
        chlog(cn, "got %.2fG from %s's grave", world.chars[co].gold / 100.0, world.chars[co].name);
        world.chars[cn].gold += world.chars[co].gold;
        world.chars[co].gold = 0;
        return 1;
    }

    return 0;
}

int GenericBrain::searched_grave(Character npc, int in)
{
    int cn = npc.nr();
    int n;

    for (n = 0; n < 160; n += sizeof(int)) {
        if (*(int *)(world.chars[cn].text[9] + n) == in) {
            return 1;
        }
    }

    return 0;
}

void GenericBrain::remember_grave(Character npc, int in)
{
    int cn = npc.nr();
    memmove(world.chars[cn].text[9] + sizeof(int), world.chars[cn].text[9],
            sizeof(world.chars[cn].text[9]) - sizeof(int));

    *(int *)(world.chars[cn].text[9]) = in;
}

int GenericBrain::find_grave(Character npc)
{
    int cn = npc.nr();
    int x, y, in;

    for (y = max(world.chars[cn].y - 8, 1); y < min(world.chars[cn].y + 8, MAPY - 1); y++) {
        for (x = max(world.chars[cn].x - 8, 1); x < min(world.chars[cn].x + 8, MAPX - 1); x++) {
            if ((in = world.map[x + y * MAPX].it) != 0) {
                if (world.items[in].temp == IT_TOMBSTONE &&
                    game().visibility.can_go(world.chars[cn].x, world.chars[cn].y, world.items[in].x,
                                             world.items[in].y) &&
                    Character(cn).sees(Item(in)) && !searched_grave(Character(cn), in)) {
                    if (!loot_grave(Character(cn), in)) {
                        remember_grave(Character(cn), in);
                        world.chars[cn].flags &= ~CF_ISLOOTING;
                    } else {
                        world.chars[cn].flags |= CF_ISLOOTING;
                    }
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* frustration grows with failed actions, a success resets it */
void GenericBrain::count_frustration(Character npc)
{
    int cn = npc.nr();

    if (world.chars[cn].last_action == ERR_SUCCESS) {
        world.chars[cn].data[NPD_FRUST] = 0; // reset frust with successful action
    } else if (world.chars[cn].last_action == ERR_FAILED) {
        world.chars[cn].data[NPD_FRUST]++; // increase frust with failed action
    }
}

/* evil NPCs loot graves when the gods allow it */
int GenericBrain::loot_graves(Character npc)
{
    int cn = npc.nr();

    // are we supposed to loot graves?
    if (world.chars[cn].alignment < 0 && (world.globals->flags & GF_LOOTING) &&
        ((cn & 15) == (world.globals->ticker & 15) || (world.chars[cn].flags & CF_ISLOOTING)) &&
        world.chars[cn].temp != CT_COMPANION) {
        if (find_grave(Character(cn))) {
            return 1;
        }
    }

    return 0;
}

/* go where someone shouted for help (our help code) */
int GenericBrain::answer_shout(Character npc)
{
    int cn = npc.nr();
    int m;

    // did someone call help? - high prio
    if (world.chars[cn].data[NPD_SHOUTTIME] &&
        world.chars[cn].data[NPD_SHOUTTIME] + TICKS * 120 > world.globals->ticker &&
        world.chars[cn].data[NPD_SHOUTPOS]) {
        m = world.chars[cn].data[NPD_SHOUTPOS];
        world.chars[cn].goto_x = m % MAPX + frust_x_off(world.globals->ticker);
        world.chars[cn].goto_y = m / MAPX + frust_y_off(world.globals->ticker);
        world.chars[cn].data[NPD_JOBPRIO] = 2;
        return 1;
    }

    return 0;
}

/* go where we last saw an enemy, for 30 seconds */
int GenericBrain::seek_enemy(Character npc)
{
    int cn = npc.nr();
    int m;

    // go to last known enemy position and stay there for up to 30 seconds
    if (world.chars[cn].data[NPD_ENEMYPOSTIME] &&
        world.chars[cn].data[NPD_ENEMYPOSTIME] + TICKS * 30 > world.globals->ticker) {
        m = world.chars[cn].data[NPD_ENEMYPOS];
        world.chars[cn].goto_x = m % MAPX + frust_x_off(world.chars[cn].data[NPD_FRUST]);
        world.chars[cn].goto_y = m / MAPX + frust_y_off(world.chars[cn].data[NPD_FRUST]);
        return 1;
    }

    return 0;
}

/* hurt: rest */
int GenericBrain::rest_when_hurt(Character npc)
{
    int cn = npc.nr();

    if (world.chars[cn].a_hp < world.chars[cn].hp[5] * 750) // we're hurt: rest
    {
        return 1;
    }

    return 0;
}

/* close our doors when nobody stands in or next to them */
int GenericBrain::close_doors(Character npc)
{
    int cn = npc.nr();
    int n, m, in;

    for (n = NPD_DOOR1ST; n <= NPD_DOORLAST; n++) // close door, medium prio
    {
        if ((m = world.chars[cn].data[n]) != 0) {
            // check if the door is free:
            if (!world.map[m].ch && !world.map[m].to_ch && !world.map[m + 1].ch && !world.map[m + 1].to_ch &&
                !world.map[m - 1].ch && !world.map[m - 1].to_ch && !world.map[m + MAPX].ch &&
                !world.map[m + MAPX].to_ch && !world.map[m - MAPX].ch && !world.map[m - MAPX].to_ch) {
                in = world.map[m].it;
                if (in && world.items[in].active) {
                    world.chars[cn].misc_action = DR_USE;
                    world.chars[cn].misc_target1 = m % MAPX;
                    world.chars[cn].misc_target2 = m / MAPX;
                    world.chars[cn].data[NPD_JOBPRIO] = 1;
                    return 1;
                }
            }
        }
    }

    return 0;
}

/* keep our lights burning */
int GenericBrain::light_lamps(Character npc)
{
    int cn = npc.nr();
    int n, m, in;

    for (n = NPD_LIGHT1ST; n <= NPD_LIGHTLAST; n++) // activate light, medium prio
    {
        if ((m = world.chars[cn].data[n]) != 0 && m < MAPX * MAPY) {
            in = world.map[m].it;
            if (in && !world.items[in].active) {
                world.chars[cn].misc_action = DR_USE;
                world.chars[cn].misc_target1 = m % MAPX;
                world.chars[cn].misc_target2 = m / MAPX;
                world.chars[cn].data[NPD_JOBPRIO] = 1;
                return 1;
            }
        }
    }

    return 0;
}

/* walk from patrol stop to patrol stop, resting at each */
int GenericBrain::patrol(Character npc)
{
    int cn = npc.nr();
    int n, x, y, m;

    if (world.chars[cn].data[NPD_PATROL1ST]) // patrol, low
    {
        n = world.chars[cn].data[NPD_NEXTSTOP];
        if (n < 10 || n > 18) {
            world.chars[cn].data[NPD_NEXTSTOP] = n = 10;
        }

        if (world.chars[cn].data[NPD_RESTTIME] > world.globals->ticker) {
            return 1;
        }

        m = world.chars[cn].data[n];
        x = m % MAPX + frust_x_off(world.chars[cn].data[NPD_FRUST]);
        y = m / MAPX + frust_y_off(world.chars[cn].data[NPD_FRUST]);
        if (world.chars[cn].data[NPD_FRUST] > 20 || abs(world.chars[cn].x - x) + abs(world.chars[cn].y - y) < 4) {
            if (world.chars[cn].data[NPD_FRUST] <= 20) {
                if (world.chars[cn].data[NPD_PATROLREST]) {
                    world.chars[cn].data[NPD_RESTTIME] = world.globals->ticker + world.chars[cn].data[NPD_PATROLREST];
                }
            }

            n++;
            if (n > 18) {
                n = 10;
            }
            if (world.chars[cn].data[n] == 0) {
                n = 10;
            }

            world.chars[cn].data[NPD_NEXTSTOP] = n;
            world.chars[cn].data[NPD_FRUST] = 0;

            return 1;
        }
        world.chars[cn].goto_x = x;
        world.chars[cn].goto_y = y;
        world.chars[cn].data[NPD_JOBPRIO] = 0;
        return 1;
    }

    return 0;
}

/* walk about at random, maybe not too far from the resting position */
int GenericBrain::random_walk(Character npc)
{
    int cn = npc.nr();
    int x, y, panic;

    if (world.chars[cn].data[NPD_RANDWALK]) //random walk, low
    {
        world.chars[cn].data[NPD_JOBPRIO] = 0;
        if (world.chars[cn].data[NPD_ELAPSED] < 1) {
            world.chars[cn].data[NPD_ELAPSED] = world.chars[cn].data[NPD_RANDWALK];

            for (panic = 0; panic < 5; panic++) {
                x = world.chars[cn].x - 5 + RANDOM(11);
                y = world.chars[cn].y - 5 + RANDOM(11);

                if (x < 1 || x >= MAPX || y < 1 || y > MAPX) {
                    continue;
                }

                if (world.chars[cn].data[NPD_RANDWALKDIST]) // too far away from origin?
                {
                    int xo, yo;

                    xo = world.chars[cn].data[NPD_RESTPOS] % MAPX;
                    yo = world.chars[cn].data[NPD_RESTPOS] / MAPX;

                    if (abs(x - xo) + abs(y - yo) > world.chars[cn].data[NPD_RANDWALKDIST]) {
                        if (Tile(xo + yo * MAPX).can_enter()) {
                            world.chars[cn].goto_x = xo;
                            world.chars[cn].goto_y = yo;
                            return 1;
                        } else if (Tile(xo + 1 + yo * MAPX).can_enter()) {
                            world.chars[cn].goto_x = xo + 1;
                            world.chars[cn].goto_y = yo;
                            return 1;
                        } else if (Tile(xo - 1 + yo * MAPX).can_enter()) {
                            world.chars[cn].goto_x = xo - 1;
                            world.chars[cn].goto_y = yo;
                            return 1;
                        } else if (Tile(xo + yo * MAPX + MAPX).can_enter()) {
                            world.chars[cn].goto_x = xo;
                            world.chars[cn].goto_y = yo + 1;
                            return 1;
                        } else if (Tile(xo + yo * MAPX - MAPX).can_enter()) {
                            world.chars[cn].goto_x = xo;
                            world.chars[cn].goto_y = yo - 1;
                            return 1;
                        } else {
                            continue;
                        }
                    }
                }

                if (!Tile(x + y * MAPX).can_enter()) {
                    continue;
                }
                if (!game().visibility.can_go(world.chars[cn].x, world.chars[cn].y, x, y)) {
                    continue;
                }
                break;
            }

            if (panic == 5) {
                return 1;
            }

            world.chars[cn].goto_x = x;
            world.chars[cn].goto_y = y;
            return 1;

        } else {
            world.chars[cn].data[NPD_ELAPSED]--;
        }

        return 1;
    }

    return 0;
}

/* go to our resting position and face its direction */
int GenericBrain::go_to_rest(Character npc)
{
    int cn = npc.nr();
    int x, y, m;

    if (world.chars[cn].data[NPD_RESTPOS]) // resting position, lowest prio
    {
        m = world.chars[cn].data[NPD_RESTPOS];
        x = m % MAPX + frust_x_off(world.chars[cn].data[NPD_FRUST]);
        y = m / MAPX + frust_y_off(world.chars[cn].data[NPD_FRUST]);

        world.chars[cn].data[NPD_JOBPRIO] = 0;
        if (world.chars[cn].x != x || world.chars[cn].y != y) {
            world.chars[cn].goto_x = x;
            world.chars[cn].goto_y = y;
            return 1;
        }

        if (world.chars[cn].dir != world.chars[cn].data[NPD_RESTDIR]) {
            world.chars[cn].misc_action = DR_TURN;

            switch (world.chars[cn].data[NPD_RESTDIR]) {
            case DX_UP:
                world.chars[cn].misc_target1 = x;
                world.chars[cn].misc_target2 = y - 1;
                break;
            case DX_DOWN:
                world.chars[cn].misc_target1 = x;
                world.chars[cn].misc_target2 = y + 1;
                break;
            case DX_LEFT:
                world.chars[cn].misc_target1 = x - 1;
                world.chars[cn].misc_target2 = y;
                break;
            case DX_RIGHT:
                world.chars[cn].misc_target1 = x + 1;
                world.chars[cn].misc_target2 = y;
                break;
            case DX_LEFTUP:
                world.chars[cn].misc_target1 = x - 1;
                world.chars[cn].misc_target2 = y - 1;
                break;
            case DX_LEFTDOWN:
                world.chars[cn].misc_target1 = x - 1;
                world.chars[cn].misc_target2 = y + 1;
                break;
            case DX_RIGHTUP:
                world.chars[cn].misc_target1 = x + 1;
                world.chars[cn].misc_target2 = y - 1;
                break;
            case DX_RIGHTDOWN:
                world.chars[cn].misc_target1 = x + 1;
                world.chars[cn].misc_target2 = y + 1;
                break;
            default:
                world.chars[cn].misc_action = DR_IDLE;
                break;
            }
            return 1;
        }
    }

    return 0;
}

/* after five minutes, greet everyone again */
void GenericBrain::forget_greetings(Character npc)
{
    int cn = npc.nr();
    int n;

    // reset talked-to list
    if (world.chars[cn].data[NPD_GREETTIME] + (TICKS * 60 * 5) < world.globals->ticker) {
        if (world.chars[cn].data[NPD_TALK1ST]) {
            for (n = NPD_TALK1ST; n <= NPD_TALKLAST; n++) {
                world.chars[cn].data[NPD_TALK1ST] = 1; // hope we never have a character nr 1!
            }
        }
        world.chars[cn].data[NPD_GREETTIME] = world.globals->ticker;
    }
}

/* Shiva (NSS_SHIVA): with mana to spare and few of its monsters about, it relights a candle or summons a monster per unlit one */
void GenericBrain::shiva_summons(Character npc)
{
    int cn = npc.nr();
    int n, m, in, co;

    // special sub-proc for Shiva (black stronghold mage)
    if (world.chars[cn].data[NPD_SPECIALSUB] == NSS_SHIVA && world.chars[cn].a_mana > world.chars[cn].mana[5] * 900) {
        for (n = 1, m = 0; n < MAXCHARS; n++) {
            if (world.chars[n].used != USE_ACTIVE) {
                continue;
            }
            if (world.chars[n].flags & (CF_BODY | CF_RESPAWN)) {
                continue;
            }
            if (world.chars[n].data[CHD_GROUP] == 27) {
                m++;
            }
        }

        if (m < 15) {
            n = 0;

            in = world.map[446 + 347 * MAPX].it;
            if (in) {
                if (!world.items[in].active) {
                    n++;
                } else {
                    if (relight_candle(Character(cn), in)) {
                        return;
                    }
                }
            }
            in = world.map[450 + 351 * MAPX].it;
            if (in) {
                if (!world.items[in].active) {
                    n++;
                } else {
                    if (relight_candle(Character(cn), in)) {
                        return;
                    }
                }
            }
            in = world.map[457 + 348 * MAPX].it;
            if (in) {
                if (!world.items[in].active) {
                    n++;
                } else {
                    if (relight_candle(Character(cn), in)) {
                        return;
                    }
                }
            }
            in = world.map[457 + 340 * MAPX].it;
            if (in) {
                if (!world.items[in].active) {
                    n++;
                } else {
                    if (relight_candle(Character(cn), in)) {
                        return;
                    }
                }
            }
            in = world.map[449 + 340 * MAPX].it;
            if (in) {
                if (!world.items[in].active) {
                    n++;
                } else {
                    if (relight_candle(Character(cn), in)) {
                        return;
                    }
                }
            }

            if (n) {
                for (m = 0; m < n; m++) {
                    co = Npc::spawn(CT_SHIVA1ST + m, 0).nr();
                    if (!co) {
                        do_sayx(cn, "create char (%d)", m);
                        break;
                    }
                    if (!Character(co).place_near(452, 345)) {
                        do_sayx(cn, "drop char (%d)", m);
                        Character(co).destroy_items();
                        world.chars[co].used = USE_EMPTY;
                        break;
                    }
                    fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
                }
                fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
                do_sayx(cn, "Khuzak gurawin duskar!");
                world.chars[cn].a_mana -= n * 100 * 1000;
                chlog(cn, "created %d new monsters", n);
            }
        }
        world.chars[cn].a_mana -= 100 * 1000;
    }
}

/* when the NPC has nothing to do: the first step that finds something
   ends the search */
void GenericBrain::low(Character npc) const
{
    count_frustration(npc);
    if (loot_graves(npc)) {
        return;
    }
    if (answer_shout(npc)) {
        return;
    }
    if (seek_enemy(npc)) {
        return;
    }
    if (rest_when_hurt(npc)) {
        return;
    }
    if (close_doors(npc)) {
        return;
    }
    if (light_lamps(npc)) {
        return;
    }
    if (patrol(npc)) {
        return;
    }
    if (random_walk(npc)) {
        return;
    }
    if (go_to_rest(npc)) {
        return;
    }
    forget_greetings(npc);
    shiva_summons(npc);
}

void update_shop(int cn)
{
    int n, m, x, z, in, temp;
    int sale[10];

    for (n = 0; n < 10; n++) {
        sale[n] = world.chars[cn].data[n];
    }

    // check if we have free space (at least 10)
    Character(cn).sort_inventory("v");
    for (n = m = x = 0; n < 40; n++) {
        if (!(in = world.chars[cn].item[n])) {
            m++;
        } else {
            for (z = 0; z < 10; z++) {
                if (world.items[in].temp == sale[z]) {
                    sale[z] = 0;
                    break;
                }
            }
            if (z == 10) {
                x = n;
            }
        }
    }
    if (m < 2 && world.chars[cn].item[x]) {
        in = world.chars[cn].item[x];

        if (RANDOM(2) && (world.items[in].flags & IF_DONATE)) {
            god_donate_item(in, 0);
        } else {
            world.items[in].used = USE_EMPTY;
        }
        world.chars[cn].item[x] = 0;
    }

    // check if our store is complete
    for (n = 0; n < 10; n++) {
        temp = sale[n];
        if (!temp) {
            continue;
        }
        in = Item::create(temp).nr();
        if (in) {
            if (!Character(cn).take(Item(in))) {
                world.items[in].used = USE_EMPTY;
            }
        }
    }

    // small-repair all items (set current max_damage and age to zero)
    // junk all items needing serious repair
    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) != 0) {
            if (world.items[in].damage_state || (world.items[in].flags & IF_SHOPDESTROY)) {
                world.items[in].used = USE_EMPTY;
                world.chars[cn].item[n] = 0;
            } else {
                world.items[in].current_damage = 0;
                world.items[in].current_age[0] = 0;
                world.items[in].current_age[1] = 0;
            }
        }
    }
    Character(cn).sort_inventory("v");
}
