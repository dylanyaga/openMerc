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
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"
#include "game/tick.h"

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
    npc.set_data(NPD_NOSLEEP, TICKS * 60);

    if (attacker.nr() && attacker.has(CF_PLAYER) && npc->alignment == 10000 &&
        (strcmp(npc->name, "Peacekeeper") || npc->a_hp < npc->hp[5] * 500) &&
        npc.data(NPD_GODCALL) < world.globals->ticker) {
        do_sayx(npc.nr(), "Skua! Protect the innocent! Send me a Peacekeeper!");
        fx_add_effect(FX_GOODMAGIC, 0, npc->x, npc->y, 0);
        npc.set_data(NPD_GODCALL, world.globals->ticker + TICKS * 60 * 1);

        Character keeper = Character::create(CT_PEACEKEEPER, 1);
        keeper->temp = CT_COMPANION;
        keeper.set_data(CHD_GROUP, 65536 + npc.nr());     // set group
        keeper.set_data(NPD_HELPGROUP, 65536 + npc.nr()); // protect all other members of this group

        /* make thrall harmless */
        keeper.set_data(NPD_FIGHTMODE, 0);                                          // do not interfere in fights
        keeper.set_data(NPD_FRUST, 0);                                              // no walking around
        keeper.set_data(NPD_ATTACKGROUP1ST, 0);                                     // don't attack anyone
        keeper.set_data(CHD_ENEMY1ST, attacker.nr() | (attacker.identity() << 16)); // attacker is enemy
        keeper.set_data(CHD_MASTER, npc.nr());                                      // obey and protect enthraller
        keeper.set_data(NPD_DIEAT, world.globals->ticker + 120 * TICKS);            // make her vanish after 2 minutes
        keeper.set_data(NPD_GODCALL,
                        world.globals->ticker +
                                TICKS * 60 * 1); // and make sure thralled peacies don't summon more than one more

        strcpy(keeper->name, "Shadow of Peace");
        strcpy(keeper->reference, "Shadow of Peace");
        strcpy(keeper->description, "You see a Shadow of Peace.");

        if (!keeper.place_near(attacker->x, attacker->y)) {
            keeper.destroy_items();
            keeper->used = 0;
        }
    }

    if (npc->alignment > 1000 && npc.data(NPD_GODCALL) < world.globals->ticker && npc->a_mana < npc->mana[5] * 333) {
        do_sayx(npc.nr(), "Skua! Help me!");
        npc.set_data(NPD_GODCALL, world.globals->ticker + TICKS * 60 * 2);
        npc->a_mana = npc->mana[5] * 1000;
        fx_add_effect(FX_GOODMAGIC, 0, npc->x, npc->y, 0);
    }

    if (npc.data(NPD_SHOUTCODE) &&
        npc->a_hp < npc->hp[5] * 666) // we're supposed to shout for help if attacked and HP below 2/3rd
    {
        if (npc.data(NPD_SHOUTTIME) + TICKS * 60 < world.globals->ticker) // shout every 60 seconds
        {
            npc.set_data(NPD_SHOUTPOS, 0);
            npc.set_data(NPD_SHOUTTIME, world.globals->ticker);
            npc_saytext_n(npc.nr(), 4, attacker->name);
            npc.call_for_help(NT_SHOUT, npc.nr(), npc.data(NPD_SHOUTCODE), npc->x, npc->y);
        }
    }

    if (!npc.sees(attacker)) // we have been attacked but cannot see the attacker
    {
        npc.set_data(NPD_INVISATTACK, world.globals->ticker + TICKS * 30);
        return 1;
    }

    // fight back when attacked - all NPCs do this:
    if (npc_add_enemy(npc.nr(), attacker.nr(), 1)) {
        npc_saytext_n(npc.nr(), 1, attacker->name);
        chlog(npc.nr(), "Added %s to kill list for attacking me", attacker->name);
    }

    return 1;
}

int GenericBrain::gothit(Character npc, Character attacker, int dam)
{
    if (gotattack(npc, attacker, dam)) {
        return 1;
    }

    return 0;
}

int GenericBrain::gotmiss(Character npc, Character attacker)
{
    if (gotattack(npc, attacker, 0)) {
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
    int n, idx;

    if (npc->attack_cn == victim.nr()) {
        npc->attack_cn = 0;
    }
    npc.set_data(NPD_ENEMYPOS, npc->data[NPD_ENEMYPOSTIME] = npc->data[NPD_INVISATTACK] = 0);

    idx = victim.nr() | (victim.identity() << 16);

    for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) // remove enemy
    {
        if (npc.data(n) == idx) {
            // add expansion checks and a handler for texts !!!
            if (npc.nr() == killer.nr()) {
                npc_saytext_n(npc.nr(), 0, victim->name);
            }
            npc.set_data(n, 0);
            return 1;
        }
    }

    return 0;
}

int GenericBrain::didkill(Character npc, Character victim)
{
    if (killed(npc, npc, victim)) {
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
    if (killed(npc, killer, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::seeattack(Character npc, Character attacker, Character victim)
{
    int diff, ret, c2, c3;

    npc.set_data(NPD_NOSLEEP, TICKS * 60);

    if (!npc.sees(victim)) {
        return 1; // processed it: we cannot see the defender, so ignore it
    }
    if (!npc.sees(attacker)) {
        return 1; // processed it: we cannot see the attacker, so ignore it
    }
    if (npc.data(NPD_FIGHTMODE)) // prevent fight mode
    {
        diff = (attacker->alignment - 50) - victim->alignment;
        if (diff <= 0) {
            if (npc.data(NPD_FIGHTMODE) > 0) {
                ret = npc_add_enemy(npc.nr(), attacker.nr(), 1);
                c2 = attacker.nr();
                c3 = victim.nr();
            } else {
                ret = npc_add_enemy(npc.nr(), victim.nr(), 1);
                c2 = victim.nr();
                c3 = attacker.nr();
            }
        } else {
            if (npc.data(NPD_FIGHTMODE) > 0) {
                ret = npc_add_enemy(npc.nr(), victim.nr(), 1);
                c2 = victim.nr();
                c3 = attacker.nr();
            } else {
                ret = npc_add_enemy(npc.nr(), attacker.nr(), 1);
                c2 = attacker.nr();
                c3 = victim.nr();
            }
        }
        if (ret) {
            npc_saytext_n(npc.nr(), 1, Character(c2)->name);
            chlog(npc.nr(), "Added %s to kill list for attacking %s (prevent fight)", Character(c2)->name,
                  Character(c3)->name);
        }
        return 1;
    }

    if (npc.data(NPD_PROTECTTEMP)) // protect char (by temp)
    {
        if (victim->temp == npc.data(NPD_PROTECTTEMP)) {
            ret = npc_add_enemy(npc.nr(), attacker.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect char)", attacker->name, victim->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, victim.nr());
            }
        }
        if (attacker->temp == npc.data(NPD_PROTECTTEMP)) {
            ret = npc_add_enemy(npc.nr(), victim.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect char)", victim->name,
                      attacker->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, attacker.nr());
            }
        }
    }

    if (npc.data(CHD_MASTER)) // protect char (by nr)
    {
        if (victim.nr() == npc.data(CHD_MASTER)) {
            ret = npc_add_enemy(npc.nr(), attacker.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect char)", attacker->name, victim->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, victim.nr());
            }
        }
        if (attacker.nr() == npc.data(CHD_MASTER)) {
            ret = npc_add_enemy(npc.nr(), victim.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect char)", victim->name,
                      attacker->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, attacker.nr());
            }
        }
    }

    if (npc.data(NPD_HELPGROUP)) // protect by group
    {
        if (npc.data(NPD_HELPGROUP) == victim.data(CHD_GROUP)) {
            ret = npc_add_enemy(npc.nr(), attacker.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect group)", attacker->name, victim->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, victim.nr());
            }
        }
        if (npc.data(NPD_HELPGROUP) == attacker.data(CHD_GROUP)) {
            ret = npc_add_enemy(npc.nr(), victim.nr(), 1);
            if (ret) {
                npc_saytext_n(npc.nr(), 1, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect group)", victim->name,
                      attacker->name);
            }
            if (!npc.data(NPD_FRIENDHURT)) {
                npc.set_data(NPD_FRIENDHURT, attacker.nr());
            }
        }
    }

    if (victim->temp == CT_COMPANION && victim.data(CHD_MASTER) == npc.nr()) // MY ghost companion
    {
        if (!npc.data(NPD_FRIENDHURT)) {
            npc.set_data(NPD_FRIENDHURT, victim.nr());
        }
    }

    if (attacker->temp == CT_COMPANION && attacker.data(CHD_MASTER) == npc.nr()) // MY ghost companion
    {
        if (!npc.data(NPD_FRIENDHURT)) {
            npc.set_data(NPD_FRIENDHURT, attacker.nr());
        }
    }

    return 0;
}

int GenericBrain::seehit(Character npc, Character attacker, Character victim)
{
    if (seeattack(npc, attacker, victim)) {
        return 1;
    }
    if (see(npc, attacker)) {
        return 1;
    }
    if (see(npc, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::seemiss(Character npc, Character attacker, Character victim)
{
    if (seeattack(npc, attacker, victim)) {
        return 1;
    }
    if (see(npc, attacker)) {
        return 1;
    }
    if (see(npc, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::give(Character npc, Character giver, int in, int money)
{
    int nr, ar;

    if (giver.has(CF_PLAYER | CF_USURP)) {
        npc.set_data(NPD_NOSLEEP, TICKS * 60);
    } else if (!group_active(npc.nr())) {
        return 0;
    }

    if (in && npc.data(NPD_WANTITEM) == Item(in)->temp) {
        if (npc.data(NPD_WANTITEM) == IT_BLACKCANDLE && npc->temp == CT_CANDLEGUARD) // hack for black candle
        {
            giver->data[CHD_CANDLES]++;

            npc.release(Item(in));
            Item(in)->used = USE_EMPTY; // silently destroy the item.

            do_sayx(npc.nr(), "Ah, a black candle! Great work, %s! Now we will have peace for a while...", giver->name);
            game().map.area_log(npc, Character(), npc->x, npc->y, 1, "The Cityguard is impressed by %s's deed.\n",
                                giver->name);

        } else {
            do_sayx(npc.nr(), "Thank you %s. That's the %s I wanted.", giver->name, Item(in)->reference);
        }

        /* quest-requested items */
        if ((nr = npc.data(NPD_TEACHSKILL)) != 0) {
            // hack for stun=bash and curse=surround:
            if (nr == SK_STUN && (giver->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (giver->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_SURROUND;
            }
            if (nr == SK_STUN && (giver->kindred & KIN_SEYAN_DU) && giver->skill[SK_STUN][0]) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (giver->kindred & KIN_SEYAN_DU) && giver->skill[SK_CURSE][0]) {
                nr = SK_SURROUND;
            }

            if (nr == SK_STUN && (giver->kindred & KIN_SEYAN_DU)) {
                do_sayx(npc.nr(), "Bring me the item again to learn Immunity, %s!", giver->name);
            }
            if (nr == SK_CURSE && (giver->kindred & KIN_SEYAN_DU)) {
                do_sayx(npc.nr(), "Bring me the item again to learn Surround Hit, %s!", giver->name);
            }
            // end hack
            do_sayx(npc.nr(), "Now I'll teach you %s.", skilltab[nr].name);
            if (giver->skill[nr][0]) {
                do_sayx(npc.nr(), "But you already know %s, %s!", skilltab[nr].name, giver->name);
                npc.release(Item(in));
                giver.take(Item(in));
                giver.log(1, "%s did not accept the %s.\n", npc->reference, Item(in)->name);
            } else {
                giver->skill[nr][0] = 1;
                giver.log(0, "You learned %s!\n", skilltab[nr].name);
                giver.update();
                if ((nr = npc.data(NPD_TEACHEXP)) != 0) {
                    do_sayx(npc.nr(), "Now I'll teach you a bit about life, the world and everything, %s.",
                            giver->name);
                    giver.give_exp(nr, 0, -1);
                }
                npc.release(Item(in));
                Item(in)->used = USE_EMPTY; // silently destroy the item.
            }
        }

        /* items with a return gift */
        if ((nr = npc.data(NPD_GIVEITEM)) != 0) {
            do_sayx(npc.nr(), "Here is your %s in exchange.", ItemTemplate(nr)->reference);
            npc.release(Item(in));
            Item(in)->used = USE_EMPTY;
            in = Item::create(nr).nr();
            giver.take(Item(in));
        }

        /* special for riddle givers */
        ar = npc.data(NPD_KNOWAREA);
        if (Character(giver.nr()).is_player() && (ar >= RIDDLE_MIN_AREA) && (ar <= RIDDLE_MAX_AREA)) {
            /* is this riddler asking someone else? */
            Character guesser = game().riddles.guesser(npc);
            if (guesser && guesser.nr() != giver.nr()) {
                do_sayx(npc.nr(), "I'm still riddling %s; please come back later!\n", guesser->name);
                npc.release(Item(in));
                giver.take(Item(in));
                return 0;
            }

            /* ok to destroy the gift now */
            giver.release(Item(in));
            Item(in)->used = USE_EMPTY;
            /* Select and ask a riddle */
            game().riddles.pose(npc, giver);
        }

    } else if (!in && money) {
        do_sayx(npc.nr(), "I don't take money from you!");
        giver->gold += money;
        npc->gold -= money;
    } else {
        npc.release(Item(in));
        giver.take(Item(in));
        giver.log(1, "%s did not accept the %s.\n", npc->reference, Item(in)->name);
    }

    return 0;
}

int CityGuardSight::see(Character npc, Character other) const
{
    int flag = city;
    int n;

    if (other.data(CHD_GROUP) == 27) // shout if enemy in sight (!)
    {
        if (npc.data(NPD_SHOUTTIME) + TICKS * 180 < world.globals->ticker) // shout every 180 seconds
        {
            npc.set_data(NPD_SHOUTPOS, 0);
            npc.set_data(NPD_SHOUTTIME, world.globals->ticker);
            npc_saytext_n(npc.nr(), 4, other->name);
            npc.call_for_help(NT_SHOUT, npc.nr(), npc.data(NPD_SHOUTCODE), npc->x, npc->y);

            // shout for players too
            for (n = 1; n < MAXCHARS; n++) {
                if (Character(n).has(CF_PLAYER | CF_USURP) && Character(n)->used == USE_ACTIVE &&
                    !Character(n).has(CF_NOSHOUT)) {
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

    if (Character(cn).is_building()) {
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
    int n, idx, indoor1, indoor2;
    int x1, x2, y1, y2, dist, ret, cnt;

    if (other.has(CF_PLAYER | CF_USURP)) {
        npc.set_data(NPD_NOSLEEP, TICKS * 60);
    } else if (!group_active(npc.nr())) {
        return 0;
    }

    if (!npc.sees(other)) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    /* CS, 000209: Check for Ghost Companion seeing his master */
    if (npc->temp == CT_COMPANION && other.nr() == npc.data(CHD_MASTER)) {
        // happy to see master, timeout reset
        npc.set_data(NPD_NOSEEMASTER, world.globals->ticker + COMPANION_TIMEOUT);
    }

    // special sub driver
    if (npc.data(NPD_SPECIALSUB)) {
        const NpcSight *sight = npc_sight(npc.data(NPD_SPECIALSUB));

        ret = sight ? sight->see(npc, other) : 0;
        if (ret) {
            return 1;
        }
    }

    if (Tile::at(npc->x, npc->y).has(MF_INDOORS)) {
        indoor1 = 1;
    } else {
        indoor1 = 0;
    }
    if (Tile::at(other->x, other->y).has(MF_INDOORS)) {
        indoor2 = 1;
    } else {
        indoor2 = 0;
    }

    // check if this is an enemy we added to our list earlier
    if (!npc->attack_cn) // only attack him if we aren't fighting already
    {
        idx = other.nr() | (other.identity() << 16);

        for (n = CHD_ENEMY1ST; n <= CHD_ENEMYZZZ; n++) {
            if (npc.data(n) == idx) {
                npc->attack_cn = other.nr();
                npc->goto_x = 0; // cancel goto (patrol)
                npc.set_data(NPD_JOBPRIO, 2);
                return 1;
            }
        }
    }

    // check if we need to attack him (by group)
    if (npc.data(NPD_ATTACKGROUP1ST)) {
        for (n = NPD_ATTACKGROUP1ST; n <= NPD_ATTACKGROUPLAST; n++) {
            if (npc.data(n) && other.data(CHD_GROUP) == npc.data(n)) {
                break;
            }
            if (npc.data(n) == 65536 && (Character(other.nr()).is_player() || (other->temp == CT_COMPANION))) {
                break;
            }
        }
        if (n == NPD_ATTACKGROUPLAST + 1) {
            if (npc.data(NPD_KEYWORD) == 2 && npc.data(NPD_ATTACKDIST)) // attack distance
            {
                dist = max(abs((npc.data(NPD_RESTPOS) % MAPX) - other->x),
                           abs((npc.data(NPD_RESTPOS) / MAPX) - other->y));
                if (dist > npc.data(NPD_ATTACKDIST)) {
                    return 0; // beyond the attack distance: ignore him
                }
            }
            if (other && npc_add_enemy(npc.nr(), other.nr(), 0)) {
                npc_saytext_n(npc.nr(), 1, other->name);
                chlog(npc.nr(), "Added %s to kill list because he's not in my group", other->name);
                return 1;
            }
        }
    }

    // attack with warning
    if (npc.data(NPD_KEYWORD) == 1 && other.has(CF_PLAYER) &&
        world.globals->ticker > npc.data(NPD_STOPTIME) + TICKS * 120) {
        x1 = other->x;
        x2 = npc.data(NPD_RESTPOS) % MAPX;
        y1 = other->y;
        y2 = npc.data(NPD_RESTPOS) / MAPX;
        dist = abs(x1 - x2) + abs(y1 - y2);
        if (dist <= npc.data(NPD_ATTACKDIST)) {
            if (npc_add_enemy(npc.nr(), other.nr(), 0)) {
                npc_saytext_n(npc.nr(), 1, other->name);
                chlog(npc.nr(), "Added %s to kill list because he didn't say the password.", other->name);
                return 1;
            }
        } else if (dist <= npc.data(NPD_ATTACKDIST) * 2 &&
                   npc.data(NPD_WARNTIME) + TICKS * 15 < world.globals->ticker) {
            npc_saytext_n(npc.nr(), 8, NULL);
            npc.set_data(NPD_WARNTIME, world.globals->ticker);
            return 1;
        }
    }

    // check if we need to talk to him
    if (!npc->attack_cn && other.has(CF_PLAYER) && npc.data(NPD_TALK1ST) && indoor1 == indoor2 &&
        npc.data(NPD_GREETTIME2) < world.globals->ticker) {
        for (n = NPD_TALK1ST; n <= NPD_TALKLAST; n++) {
            if (npc.data(n) == other.nr()) {
                break;
            }
        }
        if (n == NPD_TALKLAST + 1) {
            if (strcmp(npc->text[2], "#stunspec") == 0) {
                if ((other->kindred & KIN_TEMPLAR) || (other->kindred & KIN_ARCHTEMPLAR) ||
                    ((other->kindred & KIN_SEYAN_DU) && other->skill[SK_STUN][0])) {
                    do_sayx(npc.nr(),
                            "Hello, %s. I'll teach you Immunity, if you bring me the potion from the Skeleton Lord.",
                            other->name);
                } else {
                    do_sayx(npc.nr(),
                            "Hello, %s. I'll teach you Stun, if you bring me the potion from the Skeleton Lord.",
                            other->name);
                }
            } else if (strcmp(npc->text[2], "#cursespec") == 0) {
                if ((other->kindred & KIN_TEMPLAR) || (other->kindred & KIN_ARCHTEMPLAR) ||
                    ((other->kindred & KIN_SEYAN_DU) && other->skill[SK_STUN][0])) {
                    do_sayx(npc.nr(), "Hi, %s. Bring me a Potion of Life and I'll teach you Surround Hit.",
                            other->name);
                } else {
                    do_sayx(npc.nr(), "Hi, %s. Bring me a Potion of Life and I'll teach you Curse.", other->name);
                }
            } else {
                // here is message filter, if talking NPC is priest and player char is PURPLE we greet him
                if ((npc->temp == CT_PRIEST) && (other->kindred & KIN_PURPLE)) // priest template is 180
                {
                    do_sayx(npc.nr(), "Greetings, %s!", other->name);
                } else // if it is not priest or player is not purple we do nothing, NPC will talk as usual
                {
                    npc_saytext_n(npc.nr(), 2, other->name);
                }
            }

            npc.set_data(NPD_TALK1ST + 3, npc.data(NPD_TALK1ST + 2));
            npc.set_data(NPD_TALK1ST + 2, npc.data(NPD_TALK1ST + 1));
            npc.set_data(NPD_TALK1ST + 1, npc.data(NPD_TALK1ST));
            npc.set_data(NPD_TALK1ST, other.nr());
            npc.set_data(NPD_GREETTIME2, world.globals->ticker + TICKS * 30);

            if (npc.data(NPD_SPECIALSUB) == NSS_UNIQUEWARN) // special proc for unique warning
            {
                cnt = count_uniques(other.nr());

                if (cnt == 1) {
                    do_sayx(npc.nr(), "I see you have a sword dedicated to the gods. Make good use of it, %s.\n",
                            other->name);
                } else if (cnt > 1) {
                    do_sayx(npc.nr(),
                            "I see you have several swords dedicated to the gods. They will get angry if you keep more "
                            "than one, %s.\n",
                            other->name);
                }
            }
        }
    }
    return 0;
}

int GenericBrain::died(Character npc, Character killer)
{
    if (npc.data(NPD_DEATHTALK) && killer.nr()) {
        if (RANDOM(100) < npc.data(NPD_DEATHTALK)) {
            npc_saytext_n(npc.nr(), 3, killer->name);
        }
        return 1;
    }
    return 0;
}

int GenericBrain::shout(Character npc, Character shouter, int code, int x, int y)
{
    if (npc.data(NPD_HELPCODE) &&
        npc.data(NPD_HELPCODE) == code) // someone called help. If it's our code, we come to the rescue
    {
        npc.set_data(NPD_NOSLEEP, TICKS * 60);
        npc.set_data(NPD_SHOUTPOS, x + y * MAPX);
        npc.set_data(NPD_SHOUTTIME, world.globals->ticker);
        npc_saytext_n(npc.nr(), 5, shouter->name);

        // cancel current long-term actions:
        npc->goto_x = 0;
        npc->misc_action = 0;

        return 1;
    }

    return 0;
}

int GenericBrain::hitme(Character npc, Character other)
{
    if (!npc.sees(other)) {
        return 1;
    }

    if (npc.data(NPD_SPECIALSUB) == NSS_FLAME || npc.data(NPD_SPECIALSUB) == NSS_SHIVA) // generic or shiva
    {
        if (npc_add_enemy(npc.nr(), other.nr(), 1)) {
            npc_saytext_n(npc.nr(), 1, other->name);
            chlog(npc.nr(), "Added %s to kill list for stepping on trap", other->name);
            return 1;
        }
    }
    return 0;
}

int GenericBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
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
        xlog("Unknown NPC message for %d (%s): %d", npc.nr(), npc->name, type);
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
    if (caster->a_mana / 1000 < get_spellcost(caster.nr(), spell)) {
        return 0;
    }
    if (caster->skill[spell][0] == 0) {
        return 0;
    }
    if (target->skill[spell][5] > caster->skill[spell][5]) {
        return 0;
    }

    return 1;
}

int GenericBrain::quaff_potion(Character npc, int itemp, int stemp)
{
    int n, in;

    for (n = 0; n < 20; n++) {
        if ((in = npc->spell[n]) && Item(in)->temp == stemp) {
            return 0; // potion already active
        }
    }
    for (n = 0; n < 40; n++) {
        if ((in = npc->item[n]) && Item(in)->temp == itemp) {
            break; // find potion
        }
    }
    if (n == 40) {
        return 0; // no potion :(
    }
    game().map.area_log(npc, Character(), npc->x, npc->y, 1, "The %s uses a %s.\n", npc->name, Item(in)->name);

    Item(in).use(npc, true);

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
    // reset panic mode if expired
    if (npc.data(NPD_INVISATTACK) < world.globals->ticker) {
        npc.set_data(NPD_INVISATTACK, 0);
    }
}

/* a summoned NPC (NPD_DIEAT) vanishes at its time */
int GenericBrain::self_destruct(Character npc)
{
    // self destruct
    if (npc.data(NPD_DIEAT)) {
        if (npc.data(NPD_DIEAT) <
            TICKS * 60 * 15) // values less than 15 minutes mean it's a value set from the administration
        {                    // interface and shall wait that long...
            npc->data[NPD_DIEAT] += world.globals->ticker;
        }

        if (npc.data(NPD_DIEAT) < world.globals->ticker) {
            do_sayx(npc.nr(), "Free!");
            npc.destroy_items();
            game().map.remove(npc);
            npc->used = USE_EMPTY;
            npc.forget_as_enemy();
            return 1;
        }
    }

    return 0;
}

/* a ghost companion dies with a wrong master, or when its master neglects it */
int GenericBrain::companion_timeout(Character npc)
{
    int co;

    // Count down master-no-see timer for player ghost companions
    if (npc->temp == CT_COMPANION && npc.data(NPD_DIEAT) == 0) {
        co = npc.data(CHD_MASTER);                                                  // master
        if (!Character(co).sane() || Character(co).data(CHD_COMPANION) != npc.nr()) // mismatch
        {
            chlog(npc.nr(), "killed for bad master(%d)", co);
            die_companion(npc.nr());
            return 1;
        }
        if (world.globals->ticker > npc.data(NPD_NOSEEMASTER)) {
            Character(co)->luck--;
            chlog(npc.nr(), "Self-destructed because of neglect by %s", Character(co)->name);
            die_companion(npc.nr());
            return 1;
        }
    }

    return 0;
}

/* heal ourselves when hurt */
int GenericBrain::heal_self(Character npc)
{
    // heal us if we're hurt
    if (npc->a_hp < npc->hp[5] * 600) {
        if (npc_try_spell(npc.nr(), npc.nr(), SK_HEAL)) {
            return 1;
        }
    }

    return 0;
}

/* a garbage collector donates or destroys what it picked up */
void GenericBrain::dispose_garbage(Character npc)
{
    int in;

    // donate/destroy citem if that's our job
    if ((in = npc->citem) != 0 && npc.data(NPD_GARBAGE)) {
        if (Item(in)->damage_state || Item(in).has(IF_SHOPDESTROY) || !Item(in).has(IF_DONATE)) {
            Item(in)->used = USE_EMPTY;
            npc->citem = 0;
        } else {
            Item(in)->current_age[0] = 0;
            Item(in)->current_age[1] = 0;
            Item(in)->current_damage = 0;
            god_donate_item(in, npc.data(NPD_GARBAGE));
            npc->citem = 0;
        }
    }

    if ((in = npc->item[39]) != 0 && npc.data(NPD_GARBAGE)) {
        if (Item(in)->damage_state || Item(in).has(IF_SHOPDESTROY) || !Item(in).has(IF_DONATE)) {
            Item(in)->used = USE_EMPTY;
            npc->citem = 0;
        } else {
            Item(in)->current_age[0] = 0;
            Item(in)->current_age[1] = 0;
            Item(in)->current_damage = 0;
            god_donate_item(in, npc.data(NPD_GARBAGE));
            npc->item[39] = 0;
        }
    }
}

/* with mana to spare, keep our own spells up */
int GenericBrain::spells_on_self(Character npc)
{
    // generic spell management
    if (npc->a_mana > npc->mana[5] * 850 && npc->skill[SK_MEDIT][0]) {
        if (npc->a_mana > 75000 && npc_try_spell(npc.nr(), npc.nr(), SK_BLESS)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_PROTECT)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_MSHIELD)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_ENHANCE)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_BLESS)) {
            return 1;
        }
    }

    return 0;
}

/* walk, run or sprint by how important the job is */
void GenericBrain::set_pace(Character npc)
{
    // generic endurance management
    if (npc.data(NPD_JOBPRIO) > 1 && npc->a_end > 10000) {
        if (npc->mode != 2) {
            npc->mode = 2;
            npc.update();
        }
    } else if (npc.data(NPD_JOBPRIO) == 1 && npc->a_end > 10000) {
        if (npc->mode != 1) {
            npc->mode = 1;
            npc.update();
        }
    } else if (npc->mode != 0) {
        npc->mode = 0;
        npc.update();
    }
}

/* light up the dark */
int GenericBrain::make_light(Character npc)
{
    // create light
    if (npc.data(NPD_MAKELIGHT) > npc.data(NPD_JOBPRIO) && Tile::at(npc->x, npc->y).daylight() < 20 &&
        Tile::at(npc->x, npc->y)->light < 20) {
        if (npc_try_spell(npc.nr(), npc.nr(), SK_LIGHT)) {
            return 1;
        }
    }

    return 0;
}

/* heal our master */
int GenericBrain::protect_master(Character npc)
{
    int co;

    // make sure protected character survives
    if ((co = npc.data(CHD_MASTER)) != 0) {
        if (Character(co)->a_hp < Character(co)->hp[5] * 600) // he's hurt
        {
            if (npc_try_spell(npc.nr(), co, SK_HEAL)) {
                return 1;
            }
        }
    }

    return 0;
}

/* help a friend under attack by magic */
int GenericBrain::help_friend(Character npc)
{
    int co, cc;

    // help friend
    if ((co = npc.data(NPD_FRIENDHURT)) != 0) {
        cc = Character(co)->attack_cn;

        // bless us first if we have enough mana - makes spells more powerful
        if (npc->a_mana > get_spellcost(npc.nr(), SK_BLESS) * 2 + get_spellcost(npc.nr(), SK_PROTECT) +
                                  get_spellcost(npc.nr(), SK_ENHANCE)) {
            if (npc_try_spell(npc.nr(), npc.nr(), SK_BLESS)) {
                return 1;
            }
        }

        if (Character(co)->a_hp < Character(co)->hp[5] * 600) // he's hurt
        {
            if (npc_try_spell(npc.nr(), co, SK_HEAL)) {
                return 1;
            }
        }

        if (!can_spell(Character(co), npc, SK_PROTECT) && npc_try_spell(npc.nr(), co, SK_PROTECT)) {
            return 1;
        }
        if (!can_spell(Character(co), npc, SK_ENHANCE) && npc_try_spell(npc.nr(), co, SK_ENHANCE)) {
            return 1;
        }
        if (!can_spell(Character(co), npc, SK_BLESS) && npc_try_spell(npc.nr(), co, SK_BLESS)) {
            return 1;
        }

        // blast his enemy if our friend is losing and his enemy is our enemy as well
        if (cc && Character(co)->a_hp < Character(co)->hp[5] * 650 && npc_is_enemy(npc.nr(), cc)) {
            if (npc_try_spell(npc.nr(), cc, SK_BLAST)) {
                return 1;
            }
        }
        npc.set_data(NPD_FRIENDHURT, 0);
    }

    return 0;
}

/* potions and spells in a fight */
int GenericBrain::fight_magic(Character npc)
{
    int co;

    // generic fight-magic managemant
    if ((co = npc->attack_cn) != 0 || npc.data(NPD_INVISATTACK)) // we're fighting
    {
        if (quaff_potion(npc, IT_GREENLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use greenling pot if available
        }
        if (quaff_potion(npc, IT_RATLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use ratling pot if available
        }
        if (co && (npc->a_hp < npc->hp[5] * 600 || !RANDOM(10))) // we're losing
        {
            if (npc_try_spell(npc.nr(), co, SK_BLAST)) {
                return 1;
            }
        }

        if (co && world.globals->ticker > npc.data(NPD_STUNTIME) && npc_try_spell(npc.nr(), co, SK_STUN)) {
            npc.set_data(NPD_STUNTIME, world.globals->ticker + npc->skill[SK_STUN][5] + 18 * 8);
            return 1;
        }
        if (npc->a_mana > 75000 && npc_try_spell(npc.nr(), npc.nr(), SK_BLESS)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_PROTECT)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_MSHIELD)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_ENHANCE)) {
            return 1;
        }
        if (npc_try_spell(npc.nr(), npc.nr(), SK_BLESS)) {
            return 1;
        }
        if (co && npc_try_spell(npc.nr(), co, SK_CURSE)) {
            return 1;
        }
        if (co && world.globals->ticker > npc.data(NPD_GHOSTTIME) + TICKS * 10 &&
            npc_try_spell(npc.nr(), co, SK_GHOST)) {
            npc.set_data(NPD_GHOSTTIME, world.globals->ticker);
            return 1;
        }

        if (co && Character(co)->armor + 5 > npc->weapon) // blast always if we cannot hurt him otherwise
        {
            if (npc_try_spell(npc.nr(), co, SK_BLAST)) {
                return 1;
            }
        }
    }

    return 0;
}

/* attacked by someone invisible: walk somewhere */
int GenericBrain::panic_walk(Character npc)
{
    // did we panic?
    if (npc.data(NPD_INVISATTACK) && !npc->attack_cn && !npc->goto_x) {
        npc->goto_x = npc->x + 5 - RANDOM(10);
        npc->goto_y = npc->y + 5 - RANDOM(10);
        return 1;
    }

    return 0;
}

/* follow whom we protect */
int GenericBrain::follow(Character npc)
{
    int co;

    // are we on protect and want to follow our master?
    if (!npc->attack_cn && (co = npc.data(NPD_FOLLOW)) != 0 && follow_driver(npc.nr(), npc.data(NPD_FOLLOW))) {
        if (abs(npc->x - Character(co)->y) + abs(npc->y - Character(co)->y) > 6) {
            npc.set_data(NPD_JOBPRIO, 2);
        } else {
            npc.set_data(NPD_JOBPRIO, 1);
        }
        return 1;
    }

    return 0;
}

/* lights to turn on or off by daylight, garbage to pick up, graves to put flowers on */
int GenericBrain::look_around(Character npc)
{
    int x, y, in, indoor1, indoor2, in2;

    if (!npc.data(NPD_DAYLIGHT) && !npc.data(NPD_GARBAGE)) {
        return 0; // don't scan if we don't use the information anyway
    }
    // save some work. you need to check here if no other work needs to be done!
    if (npc.data(NPD_DAYLIGHT) && npc->misc_action == DR_USE) {
        return 0;
    }
    if (npc.data(NPD_GARBAGE) && npc->misc_action == DR_PICKUP) {
        return 0;
    }
    if (npc.data(NPD_GARBAGE) && npc->misc_action == DR_USE) {
        return 0;
    }

    if (Tile::at(npc->x, npc->y).has(MF_INDOORS)) {
        indoor1 = 1;
    } else {
        indoor1 = 0;
    }

    for (y = max(npc->y - 8, 1); y < min(npc->y + 8, MAPY - 1); y++) {
        for (x = max(npc->x - 8, 1); x < min(npc->x + 8, MAPX - 1); x++) {
            if ((in = Tile::at(x, y)->it) != 0) {
                if (Tile::at(x, y).has(MF_INDOORS)) {
                    indoor2 = 1;
                } else {
                    indoor2 = 0;
                }

                if (Item(in)->temp == npc.data(NPD_DAYLIGHT)) {
                    if (!Item(in)->active && (world.globals->dlight < 200 || indoor2)) {
                        npc->misc_action = DR_USE;
                        npc->misc_target1 = x;
                        npc->misc_target2 = y;
                        npc->goto_x = 0; // cancel goto, which stems probably from patrol
                        npc.set_data(NPD_JOBPRIO, 1);
                        return 1;
                    }

                    if (Item(in)->active && world.globals->dlight > 200 && !indoor2) {
                        npc->misc_action = DR_USE;
                        npc->misc_target1 = x;
                        npc->misc_target2 = y;
                        npc->goto_x = 0; // cancel goto, which stems probably from patrol
                        npc.set_data(NPD_JOBPRIO, 1);
                        return 1;
                    }
                }
                if (npc.data(NPD_GARBAGE) && indoor1 == indoor2 && Item(in).has(IF_TAKE) &&
                    game().visibility.can_go(npc->x, npc->y, Item(in)->x, Item(in)->y) && npc.sees(Item(in)) &&
                    Item(in)->temp != IT_REDFLOWER) {
                    npc->misc_action = DR_PICKUP;
                    npc->misc_target1 = x;
                    npc->misc_target2 = y;
                    npc->goto_x = 0;
                    npc.set_data(NPD_JOBPRIO, 1);
                    return 1;
                }
                if (npc.data(NPD_GARBAGE) && indoor1 == indoor2 && (Item(in)->driver == IDR_TOMB) &&
                    game().visibility.can_go(npc->x, npc->y, Item(in)->x, Item(in)->y) && npc.sees(Item(in))) {
                    if (Tile(x + y * MAPX + 1).can_enter() && !Tile(x + y * MAPX + 1)->it) {
                        in2 = Item::create(IT_REDFLOWER).nr();
                        Item(in2)->carried = npc.nr();
                        npc->citem = in2;

                        npc->misc_action = DR_DROP;
                        npc->misc_target1 = x + 1;
                        npc->misc_target2 = y;
                        npc->goto_x = 0;
                        npc.set_data(NPD_JOBPRIO, 1);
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
    Item candle(in);
    if (world.globals->mdtime > 2000) {
        return 0;
    }
    if (npc.data(0) >= world.globals->mdday) {
        return 0;
    }

    chlog(npc.nr(), "Created new candle, time=%d, day=%d, last day=%d", world.globals->mdtime, world.globals->mdday,
          npc.data(0));

    npc.set_data(0, world.globals->mdday + 9);

    candle->active = 0;
    if (candle->light[0] != candle->light[1] && candle->x > 0) {
        game().map.add_light(candle->x, candle->y, candle->light[0] - candle->light[1]);
    }

    fx_add_effect(FX_GOODMAGIC, 0, candle->x, candle->y, 0);
    fx_add_effect(FX_CASTERMAGIC, 0, npc->x, npc->y, 0);

    do_sayx(npc.nr(), "Shirak ishagur gorweran dulak!");

    npc->a_mana -= 800 * 1000;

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
    int m;
    Item item(in);

    if (in & 0x80000000) {
        return 0;
    }

    for (m = 0; m < 5; m++) {
        if (item->attrib[m][2] > npc->attrib[m][0]) {
            return 0;
        }
    }

    for (m = 0; m < 50; m++) {
        if (item->skill[m][2] > npc->skill[m][0]) {
            return 0;
        }
    }

    if (item->hp[2] > npc->hp[0]) {
        return 0;
    }

    if (item->end[2] > npc->end[0]) {
        return 0;
    }

    if (item->mana[2] > npc->mana[0]) {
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
    if (npc->item[38]) {
        return 0; // hack: dont take more stuff if inventory is almost full
    }
    if (npc->citem) {
        chlog(npc.nr(), "have %s in citem", Item(in)->name);
        if (npc.store_held() == -1) {
            Item(npc->citem)->used = USE_EMPTY;
            npc->citem = 0;
        }
    }

    if (Item(in)->temp == IT_GREENLINGESSENCE || Item(in)->temp == IT_RATLINGESSENCE) {
        npc->citem = in;
        Item(in)->carried = npc.nr();
        npc.store_held();
        return 1;
    }

    return 0;
}

int GenericBrain::equip_item(Character npc, int in)
{
    int n;

    if (npc->citem) {
        chlog(npc.nr(), "have %s in citem", Item(in)->name);
        if (npc.store_held() == -1) {
            Item(npc->citem)->used = USE_EMPTY;
            npc->citem = 0;
        }
    }

    for (n = 0; n < 20; n++) {
        if (!npc->worn[n] || item_value(in) > item_value(npc->worn[n])) {
            if (fits_placement(in, n)) {
                if (can_wear(npc, in)) {
                    chlog(npc.nr(), "now wearing %s", Item(in)->name);

                    // remove old item if any
                    if (npc->worn[n]) {
                        chlog(npc.nr(), "storing item");
                        npc->citem = npc->worn[n];
                        if (npc.store_held() == -1) {
                            return 0; // stop looting if our backpack is full
                        }
                    }

                    npc->worn[n] = in;
                    Item(in)->carried = npc.nr();

                    npc.update();
                    return 1;
                }
            }
        }
    }

    return 0;
}

int GenericBrain::loot_grave(Character npc, int in)
{
    int co, n;

    if (abs(npc->x - Item(in)->x) + abs(npc->y - Item(in)->y) > 1 ||
        drv_dcoor2dir(Item(in)->x - npc->x, Item(in)->y - npc->y) != npc->dir) {
        npc->misc_action = DR_USE;
        npc->misc_target1 = Item(in)->x;
        npc->misc_target2 = Item(in)->y;
        return 1;
    }

    co = Item(in).data(IDD_TOMB_BODY);

    for (n = 0; n < 20; n++) {
        if ((in = Character(co)->worn[n])) {
            if (equip_item(npc, in)) {
                chlog(npc.nr(), "got %s from %s's grave", Item(in)->name, Character(co)->name);
                Character(co)->worn[n] = 0;
                return 1;
            }
        }
    }
    for (n = 0; n < 40; n++) {
        if ((in = Character(co)->item[n])) {
            if (equip_item(npc, in)) {
                chlog(npc.nr(), "got %s from %s's grave", Item(in)->name, Character(co)->name);
                Character(co)->item[n] = 0;
                return 1;
            }
            if (want_item(npc, in)) {
                chlog(npc.nr(), "got %s from %s's grave", Item(in)->name, Character(co)->name);
                Character(co)->item[n] = 0;
                return 1;
            }
        }
    }

    if (Character(co)->gold) {
        chlog(npc.nr(), "got %.2fG from %s's grave", Character(co)->gold / 100.0, Character(co)->name);
        npc->gold += Character(co)->gold;
        Character(co)->gold = 0;
        return 1;
    }

    return 0;
}

int GenericBrain::searched_grave(Character npc, int in)
{
    int n;

    for (n = 0; n < 160; n += sizeof(int)) {
        if (*(int *)(npc->text[9] + n) == in) {
            return 1;
        }
    }

    return 0;
}

void GenericBrain::remember_grave(Character npc, int in)
{
    memmove(npc->text[9] + sizeof(int), npc->text[9], sizeof(npc->text[9]) - sizeof(int));

    *(int *)(npc->text[9]) = in;
}

int GenericBrain::find_grave(Character npc)
{
    int x, y, in;

    for (y = max(npc->y - 8, 1); y < min(npc->y + 8, MAPY - 1); y++) {
        for (x = max(npc->x - 8, 1); x < min(npc->x + 8, MAPX - 1); x++) {
            if ((in = Tile::at(x, y)->it) != 0) {
                if (Item(in)->temp == IT_TOMBSTONE &&
                    game().visibility.can_go(npc->x, npc->y, Item(in)->x, Item(in)->y) && npc.sees(Item(in)) &&
                    !searched_grave(npc, in)) {
                    if (!loot_grave(npc, in)) {
                        remember_grave(npc, in);
                        npc->flags &= ~CF_ISLOOTING;
                    } else {
                        npc->flags |= CF_ISLOOTING;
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
    if (npc->last_action == ERR_SUCCESS) {
        npc.set_data(NPD_FRUST, 0); // reset frust with successful action
    } else if (npc->last_action == ERR_FAILED) {
        npc->data[NPD_FRUST]++; // increase frust with failed action
    }
}

/* evil NPCs loot graves when the gods allow it */
int GenericBrain::loot_graves(Character npc)
{
    // are we supposed to loot graves?
    if (npc->alignment < 0 && (world.globals->flags & GF_LOOTING) &&
        ((npc.nr() & 15) == (world.globals->ticker & 15) || npc.has(CF_ISLOOTING)) && npc->temp != CT_COMPANION) {
        if (find_grave(npc)) {
            return 1;
        }
    }

    return 0;
}

/* go where someone shouted for help (our help code) */
int GenericBrain::answer_shout(Character npc)
{
    int m;

    // did someone call help? - high prio
    if (npc.data(NPD_SHOUTTIME) && npc.data(NPD_SHOUTTIME) + TICKS * 120 > world.globals->ticker &&
        npc.data(NPD_SHOUTPOS)) {
        m = npc.data(NPD_SHOUTPOS);
        npc->goto_x = m % MAPX + frust_x_off(world.globals->ticker);
        npc->goto_y = m / MAPX + frust_y_off(world.globals->ticker);
        npc.set_data(NPD_JOBPRIO, 2);
        return 1;
    }

    return 0;
}

/* go where we last saw an enemy, for 30 seconds */
int GenericBrain::seek_enemy(Character npc)
{
    int m;

    // go to last known enemy position and stay there for up to 30 seconds
    if (npc.data(NPD_ENEMYPOSTIME) && npc.data(NPD_ENEMYPOSTIME) + TICKS * 30 > world.globals->ticker) {
        m = npc.data(NPD_ENEMYPOS);
        npc->goto_x = m % MAPX + frust_x_off(npc.data(NPD_FRUST));
        npc->goto_y = m / MAPX + frust_y_off(npc.data(NPD_FRUST));
        return 1;
    }

    return 0;
}

/* hurt: rest */
int GenericBrain::rest_when_hurt(Character npc)
{
    if (npc->a_hp < npc->hp[5] * 750) // we're hurt: rest
    {
        return 1;
    }

    return 0;
}

/* close our doors when nobody stands in or next to them */
int GenericBrain::close_doors(Character npc)
{
    int n, m, in;

    for (n = NPD_DOOR1ST; n <= NPD_DOORLAST; n++) // close door, medium prio
    {
        if ((m = npc.data(n)) != 0) {
            // check if the door is free:
            if (!Tile(m)->ch && !Tile(m)->to_ch && !Tile(m + 1)->ch && !Tile(m + 1)->to_ch && !Tile(m - 1)->ch &&
                !Tile(m - 1)->to_ch && !Tile(m + MAPX)->ch && !Tile(m + MAPX)->to_ch && !Tile(m - MAPX)->ch &&
                !Tile(m - MAPX)->to_ch) {
                in = Tile(m)->it;
                if (in && Item(in)->active) {
                    npc->misc_action = DR_USE;
                    npc->misc_target1 = m % MAPX;
                    npc->misc_target2 = m / MAPX;
                    npc.set_data(NPD_JOBPRIO, 1);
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
    int n, m, in;

    for (n = NPD_LIGHT1ST; n <= NPD_LIGHTLAST; n++) // activate light, medium prio
    {
        if ((m = npc.data(n)) != 0 && m < MAPX * MAPY) {
            in = Tile(m)->it;
            if (in && !Item(in)->active) {
                npc->misc_action = DR_USE;
                npc->misc_target1 = m % MAPX;
                npc->misc_target2 = m / MAPX;
                npc.set_data(NPD_JOBPRIO, 1);
                return 1;
            }
        }
    }

    return 0;
}

/* walk from patrol stop to patrol stop, resting at each */
int GenericBrain::patrol(Character npc)
{
    int n, x, y, m;

    if (npc.data(NPD_PATROL1ST)) // patrol, low
    {
        n = npc.data(NPD_NEXTSTOP);
        if (n < 10 || n > 18) {
            npc.set_data(NPD_NEXTSTOP, n = 10);
        }

        if (npc.data(NPD_RESTTIME) > world.globals->ticker) {
            return 1;
        }

        m = npc.data(n);
        x = m % MAPX + frust_x_off(npc.data(NPD_FRUST));
        y = m / MAPX + frust_y_off(npc.data(NPD_FRUST));
        if (npc.data(NPD_FRUST) > 20 || abs(npc->x - x) + abs(npc->y - y) < 4) {
            if (npc.data(NPD_FRUST) <= 20) {
                if (npc.data(NPD_PATROLREST)) {
                    npc.set_data(NPD_RESTTIME, world.globals->ticker + npc.data(NPD_PATROLREST));
                }
            }

            n++;
            if (n > 18) {
                n = 10;
            }
            if (npc.data(n) == 0) {
                n = 10;
            }

            npc.set_data(NPD_NEXTSTOP, n);
            npc.set_data(NPD_FRUST, 0);

            return 1;
        }
        npc->goto_x = x;
        npc->goto_y = y;
        npc.set_data(NPD_JOBPRIO, 0);
        return 1;
    }

    return 0;
}

/* walk about at random, maybe not too far from the resting position */
int GenericBrain::random_walk(Character npc)
{
    int x, y, panic;

    if (npc.data(NPD_RANDWALK)) //random walk, low
    {
        npc.set_data(NPD_JOBPRIO, 0);
        if (npc.data(NPD_ELAPSED) < 1) {
            npc.set_data(NPD_ELAPSED, npc.data(NPD_RANDWALK));

            for (panic = 0; panic < 5; panic++) {
                x = npc->x - 5 + RANDOM(11);
                y = npc->y - 5 + RANDOM(11);

                if (x < 1 || x >= MAPX || y < 1 || y > MAPX) {
                    continue;
                }

                if (npc.data(NPD_RANDWALKDIST)) // too far away from origin?
                {
                    int xo, yo;

                    xo = npc.data(NPD_RESTPOS) % MAPX;
                    yo = npc.data(NPD_RESTPOS) / MAPX;

                    if (abs(x - xo) + abs(y - yo) > npc.data(NPD_RANDWALKDIST)) {
                        if (Tile(xo + yo * MAPX).can_enter()) {
                            npc->goto_x = xo;
                            npc->goto_y = yo;
                            return 1;
                        } else if (Tile(xo + 1 + yo * MAPX).can_enter()) {
                            npc->goto_x = xo + 1;
                            npc->goto_y = yo;
                            return 1;
                        } else if (Tile(xo - 1 + yo * MAPX).can_enter()) {
                            npc->goto_x = xo - 1;
                            npc->goto_y = yo;
                            return 1;
                        } else if (Tile(xo + yo * MAPX + MAPX).can_enter()) {
                            npc->goto_x = xo;
                            npc->goto_y = yo + 1;
                            return 1;
                        } else if (Tile(xo + yo * MAPX - MAPX).can_enter()) {
                            npc->goto_x = xo;
                            npc->goto_y = yo - 1;
                            return 1;
                        } else {
                            continue;
                        }
                    }
                }

                if (!Tile(x + y * MAPX).can_enter()) {
                    continue;
                }
                if (!game().visibility.can_go(npc->x, npc->y, x, y)) {
                    continue;
                }
                break;
            }

            if (panic == 5) {
                return 1;
            }

            npc->goto_x = x;
            npc->goto_y = y;
            return 1;

        } else {
            npc->data[NPD_ELAPSED]--;
        }

        return 1;
    }

    return 0;
}

/* go to our resting position and face its direction */
int GenericBrain::go_to_rest(Character npc)
{
    int x, y, m;

    if (npc.data(NPD_RESTPOS)) // resting position, lowest prio
    {
        m = npc.data(NPD_RESTPOS);
        x = m % MAPX + frust_x_off(npc.data(NPD_FRUST));
        y = m / MAPX + frust_y_off(npc.data(NPD_FRUST));

        npc.set_data(NPD_JOBPRIO, 0);
        if (npc->x != x || npc->y != y) {
            npc->goto_x = x;
            npc->goto_y = y;
            return 1;
        }

        if (npc->dir != npc.data(NPD_RESTDIR)) {
            npc->misc_action = DR_TURN;

            switch (npc.data(NPD_RESTDIR)) {
            case DX_UP:
                npc->misc_target1 = x;
                npc->misc_target2 = y - 1;
                break;
            case DX_DOWN:
                npc->misc_target1 = x;
                npc->misc_target2 = y + 1;
                break;
            case DX_LEFT:
                npc->misc_target1 = x - 1;
                npc->misc_target2 = y;
                break;
            case DX_RIGHT:
                npc->misc_target1 = x + 1;
                npc->misc_target2 = y;
                break;
            case DX_LEFTUP:
                npc->misc_target1 = x - 1;
                npc->misc_target2 = y - 1;
                break;
            case DX_LEFTDOWN:
                npc->misc_target1 = x - 1;
                npc->misc_target2 = y + 1;
                break;
            case DX_RIGHTUP:
                npc->misc_target1 = x + 1;
                npc->misc_target2 = y - 1;
                break;
            case DX_RIGHTDOWN:
                npc->misc_target1 = x + 1;
                npc->misc_target2 = y + 1;
                break;
            default:
                npc->misc_action = DR_IDLE;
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
    int n;

    // reset talked-to list
    if (npc.data(NPD_GREETTIME) + (TICKS * 60 * 5) < world.globals->ticker) {
        if (npc.data(NPD_TALK1ST)) {
            for (n = NPD_TALK1ST; n <= NPD_TALKLAST; n++) {
                npc.set_data(NPD_TALK1ST, 1); // hope we never have a character nr 1!
            }
        }
        npc.set_data(NPD_GREETTIME, world.globals->ticker);
    }
}

/* Shiva (NSS_SHIVA): with mana to spare and few of its monsters about, it relights a candle or summons a monster per unlit one */
void GenericBrain::shiva_summons(Character npc)
{
    int n, m, in, co;

    // special sub-proc for Shiva (black stronghold mage)
    if (npc.data(NPD_SPECIALSUB) == NSS_SHIVA && npc->a_mana > npc->mana[5] * 900) {
        for (n = 1, m = 0; n < MAXCHARS; n++) {
            if (Character(n)->used != USE_ACTIVE) {
                continue;
            }
            if (Character(n).has(CF_BODY | CF_RESPAWN)) {
                continue;
            }
            if (Character(n).data(CHD_GROUP) == 27) {
                m++;
            }
        }

        if (m < 15) {
            n = 0;

            in = Tile::at(446, 347)->it;
            if (in) {
                if (!Item(in)->active) {
                    n++;
                } else {
                    if (relight_candle(npc, in)) {
                        return;
                    }
                }
            }
            in = Tile::at(450, 351)->it;
            if (in) {
                if (!Item(in)->active) {
                    n++;
                } else {
                    if (relight_candle(npc, in)) {
                        return;
                    }
                }
            }
            in = Tile::at(457, 348)->it;
            if (in) {
                if (!Item(in)->active) {
                    n++;
                } else {
                    if (relight_candle(npc, in)) {
                        return;
                    }
                }
            }
            in = Tile::at(457, 340)->it;
            if (in) {
                if (!Item(in)->active) {
                    n++;
                } else {
                    if (relight_candle(npc, in)) {
                        return;
                    }
                }
            }
            in = Tile::at(449, 340)->it;
            if (in) {
                if (!Item(in)->active) {
                    n++;
                } else {
                    if (relight_candle(npc, in)) {
                        return;
                    }
                }
            }

            if (n) {
                for (m = 0; m < n; m++) {
                    co = Npc::spawn(CT_SHIVA1ST + m, 0).nr();
                    if (!co) {
                        do_sayx(npc.nr(), "create char (%d)", m);
                        break;
                    }
                    if (!Character(co).place_near(452, 345)) {
                        do_sayx(npc.nr(), "drop char (%d)", m);
                        Character(co).destroy_items();
                        Character(co)->used = USE_EMPTY;
                        break;
                    }
                    fx_add_effect(FX_GOODMAGIC, 0, Character(co)->x, Character(co)->y, 0);
                }
                fx_add_effect(FX_CASTERMAGIC, 0, npc->x, npc->y, 0);
                do_sayx(npc.nr(), "Khuzak gurawin duskar!");
                npc->a_mana -= n * 100 * 1000;
                chlog(npc.nr(), "created %d new monsters", n);
            }
        }
        npc->a_mana -= 100 * 1000;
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
