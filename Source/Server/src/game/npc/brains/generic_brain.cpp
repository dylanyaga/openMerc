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
 * The generic NPC AI: GenericBrain's steps and message handlers
 * (game/npc/brains/generic_brain.h; was driver.cpp's npc_driver_high,
 * npc_driver_low, npc_msg). The NPC data slots it uses: the top of
 * game/npc/driver.cpp.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/spell_steps.h"
#include "game/npc/frust.h"

int GenericBrain::gotattack(Npc npc, Character attacker, int dam)
{
    npc->any.awake = minutes(1);

    if (attacker.nr() && attacker.has(CF_PLAYER) && npc->alignment == 10000 &&
        (strcmp(npc->name, "Peacekeeper") || npc->a_hp < npc->hp[ST_TOTAL] * 500) &&
        npc->npc_state.god_call_time < globals()->ticker) {
        npc.speak("Skua! Protect the innocent! Send me a Peacekeeper!");
        npc.show_effect(FX_GOODMAGIC);
        npc.show_spell_visual(SPELL_VISUAL_SKUA_GRACE);
        npc->npc_state.god_call_time = globals()->ticker + minutes(1);

        Character keeper = Character::create(CT_PEACEKEEPER, 1);
        keeper->temp = CT_COMPANION;
        keeper->any.group = 65536 + npc.nr();      // set group
        keeper->npc.help_group = 65536 + npc.nr(); // protect all other members of this group

        /* make thrall harmless */
        keeper->npc.fight_mode = 0;                                                 // do not interfere in fights
        keeper->npc_state.frustration = 0;                                          // no walking around
        keeper->npc.attack_groups[0] = 0;                                           // don't attack anyone
        keeper->npc_state.enemies[0] = attacker.nr() | (attacker.identity() << 16); // attacker is enemy
        keeper->npc_state.master = npc.nr();                                        // obey and protect enthraller
        keeper->npc.die_at = globals()->ticker + minutes(2);                        // make her vanish after 2 minutes
        keeper->npc_state.god_call_time =
                globals()->ticker + minutes(1); // and make sure thralled peacies don't summon more than one more

        copy_text(keeper->name, "Shadow of Peace");
        copy_text(keeper->reference, "Shadow of Peace");
        copy_text(keeper->description, "You see a Shadow of Peace.");

        if (!keeper.place_near(attacker->x, attacker->y)) {
            keeper.destroy_items();
            keeper->used = 0;
        } else {
            keeper.show_spell_visual(SPELL_VISUAL_SKUA_SUMMON);
        }
    }

    if (npc->alignment > 1000 && npc->npc_state.god_call_time < globals()->ticker &&
        npc->a_mana < npc->mana[ST_TOTAL] * 333) {
        npc.speak("Skua! Help me!");
        npc->npc_state.god_call_time = globals()->ticker + minutes(2);
        npc->a_mana = to_milli(npc->mana[ST_TOTAL]);
        npc.show_effect(FX_GOODMAGIC);
        npc.show_spell_visual(SPELL_VISUAL_SKUA_GRACE);
    }

    if (npc->npc.shout_code &&
        npc->a_hp < npc->hp[ST_TOTAL] * 666) // we're supposed to shout for help if attacked and HP below 2/3rd
    {
        if (npc->npc_state.shout_time + minutes(1) < globals()->ticker) // shout every 60 seconds
        {
            npc->npc_state.shout_pos = 0;
            npc->npc_state.shout_time = globals()->ticker;
            npc.say_text(SAY_GUARD_SHOUT, attacker->name);
            npc.call_for_help();
        }
    }

    if (!npc.sees(attacker)) // we have been attacked but cannot see the attacker
    {
        npc->npc_state.invisible_attack = globals()->ticker + seconds(30);
        return 1;
    }

    // fight back when attacked - all NPCs do this:
    if (npc.make_enemy(attacker, 1)) {
        npc.say_text(SAY_ENEMY, attacker->name);
        chlog(npc.nr(), "Added %s to kill list for attacking me", attacker->name);
    }

    return 1;
}

int GenericBrain::on_got_hit(Npc npc, Character attacker, int dam) const
{
    if (gotattack(npc, attacker, dam)) {
        return 1;
    }

    return 0;
}

int GenericBrain::on_got_miss(Npc npc, Character attacker) const
{
    if (gotattack(npc, attacker, 0)) {
        return 1;
    }
    return 0;
}

int GenericBrain::killed(Npc npc, Character killer, Character victim)
{
    int n, idx;

    if (npc->attack_cn == victim.nr()) {
        npc->attack_cn = 0;
    }
    npc->npc_state.enemy_pos = npc->npc_state.enemy_pos_time = npc->npc_state.invisible_attack = 0;

    idx = victim.nr() | (victim.identity() << 16);

    for (n = 0; n < ENEMIES; n++) // remove enemy
    {
        if (npc->npc_state.enemies[n] == idx) {
            // add expansion checks and a handler for texts !!!
            if (npc.nr() == killer.nr()) {
                npc.say_text(SAY_KILL, victim->name);
            }
            npc->npc_state.enemies[n] = 0;
            return 1;
        }
    }

    return 0;
}

int GenericBrain::on_did_kill(Npc npc, Character victim) const
{
    if (killed(npc, npc, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::on_see_kill(Npc npc, Character killer, Character victim) const
{
    if (killed(npc, killer, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::seeattack(Npc npc, Character attacker, Character victim)
{
    int diff, ret, c2, c3;

    npc->any.awake = minutes(1);

    if (!npc.sees(victim)) {
        return 1; // processed it: we cannot see the defender, so ignore it
    }
    if (!npc.sees(attacker)) {
        return 1; // processed it: we cannot see the attacker, so ignore it
    }
    if (npc->npc.fight_mode) // prevent fight mode
    {
        diff = (attacker->alignment - 50) - victim->alignment;
        if (diff <= 0) {
            if (npc->npc.fight_mode > 0) {
                ret = npc.make_enemy(attacker, 1);
                c2 = attacker.nr();
                c3 = victim.nr();
            } else {
                ret = npc.make_enemy(victim, 1);
                c2 = victim.nr();
                c3 = attacker.nr();
            }
        } else {
            if (npc->npc.fight_mode > 0) {
                ret = npc.make_enemy(victim, 1);
                c2 = victim.nr();
                c3 = attacker.nr();
            } else {
                ret = npc.make_enemy(attacker, 1);
                c2 = attacker.nr();
                c3 = victim.nr();
            }
        }
        if (ret) {
            npc.say_text(SAY_ENEMY, Character(c2)->name);
            chlog(npc.nr(), "Added %s to kill list for attacking %s (prevent fight)", Character(c2)->name,
                  Character(c3)->name);
        }
        return 1;
    }

    if (npc->npc.protect_template) // protect char (by temp)
    {
        if (victim->temp == npc->npc.protect_template) {
            ret = npc.make_enemy(attacker, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect char)", attacker->name, victim->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = victim.nr();
            }
        }
        if (attacker->temp == npc->npc.protect_template) {
            ret = npc.make_enemy(victim, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect char)", victim->name,
                      attacker->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = attacker.nr();
            }
        }
    }

    if (npc->npc_state.master) // protect char (by nr)
    {
        if (victim.nr() == npc->npc_state.master) {
            ret = npc.make_enemy(attacker, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect char)", attacker->name, victim->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = victim.nr();
            }
        }
        if (attacker.nr() == npc->npc_state.master) {
            ret = npc.make_enemy(victim, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect char)", victim->name,
                      attacker->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = attacker.nr();
            }
        }
    }

    if (npc->npc.help_group) // protect by group
    {
        if (npc->npc.help_group == victim->any.group) {
            ret = npc.make_enemy(attacker, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, attacker->name);
                chlog(npc.nr(), "Added %s to kill list for attacking %s (protect group)", attacker->name, victim->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = victim.nr();
            }
        }
        if (npc->npc.help_group == attacker->any.group) {
            ret = npc.make_enemy(victim, 1);
            if (ret) {
                npc.say_text(SAY_ENEMY, victim->name);
                chlog(npc.nr(), "Added %s to kill list for being attacked by %s (protect group)", victim->name,
                      attacker->name);
            }
            if (!npc->npc_state.friend_hurt) {
                npc->npc_state.friend_hurt = attacker.nr();
            }
        }
    }

    if (victim->temp == CT_COMPANION && victim->npc_state.master == npc.nr()) // MY ghost companion
    {
        if (!npc->npc_state.friend_hurt) {
            npc->npc_state.friend_hurt = victim.nr();
        }
    }

    if (attacker->temp == CT_COMPANION && attacker->npc_state.master == npc.nr()) // MY ghost companion
    {
        if (!npc->npc_state.friend_hurt) {
            npc->npc_state.friend_hurt = attacker.nr();
        }
    }

    return 0;
}

int GenericBrain::seefight(Npc npc, Character attacker, Character victim) const
{
    if (seeattack(npc, attacker, victim)) {
        return 1;
    }
    if (on_see(npc, attacker)) {
        return 1;
    }
    if (on_see(npc, victim)) {
        return 1;
    }

    return 0;
}

int GenericBrain::on_see_hit(Npc npc, Character attacker, Character victim) const
{
    return seefight(npc, attacker, victim);
}

int GenericBrain::on_see_miss(Npc npc, Character attacker, Character victim) const
{
    return seefight(npc, attacker, victim);
}

int GenericBrain::on_give(Npc npc, Character giver, int in, int money) const
{
    int nr, ar;

    if (giver.is_played()) {
        npc->any.awake = minutes(1);
    } else if (!npc.group_active()) {
        return 0;
    }

    if (in && npc->npc.want_item == Item(in)->temp) {
        if (npc->npc.want_item == IT_BLACKCANDLE && npc->temp == CT_CANDLEGUARD) // hack for black candle
        {
            giver->player.candles_returned++;

            npc.release(Item(in));
            Item(in)->used = USE_EMPTY; // silently destroy the item.

            npc.speak("Ah, a black candle! Great work, %s! Now we will have peace for a while...", giver->name);
            game().map.area_log(npc, Character(), npc->x, npc->y, 1, "The Cityguard is impressed by %s's deed.\n",
                                giver->name);

        } else {
            npc.speak("Thank you %s. That's the %s I wanted.", giver->name, Item(in)->reference);
        }

        /* quest-requested items */
        if ((nr = npc->npc.teach_skill) != 0) {
            // hack for stun=bash and curse=surround:
            if (nr == SK_STUN && (giver->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (giver->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR))) {
                nr = SK_SURROUND;
            }
            if (nr == SK_STUN && (giver->kindred & KIN_SEYAN_DU) && giver->skill[SK_STUN][ST_BARE]) {
                nr = SK_IMMUN;
            }
            if (nr == SK_CURSE && (giver->kindred & KIN_SEYAN_DU) && giver->skill[SK_CURSE][ST_BARE]) {
                nr = SK_SURROUND;
            }

            if (nr == SK_STUN && (giver->kindred & KIN_SEYAN_DU)) {
                npc.speak("Bring me the item again to learn Immunity, %s!", giver->name);
            }
            if (nr == SK_CURSE && (giver->kindred & KIN_SEYAN_DU)) {
                npc.speak("Bring me the item again to learn Surround Hit, %s!", giver->name);
            }
            // end hack
            npc.speak("Now I'll teach you %s.", skill_table[nr].name);
            if (giver->skill[nr][ST_BARE]) {
                npc.speak("But you already know %s, %s!", skill_table[nr].name, giver->name);
                npc.release(Item(in));
                giver.take(Item(in));
                giver.log(1, "%s did not accept the %s.\n", npc->reference, Item(in)->name);
            } else {
                giver->skill[nr][ST_BARE] = 1;
                giver.log(0, "You learned %s!\n", skill_table[nr].name);
                giver.update();
                if ((nr = npc->npc.teach_exp) != 0) {
                    npc.speak("Now I'll teach you a bit about life, the world and everything, %s.", giver->name);
                    giver.give_exp(nr, 0, -1);
                }
                npc.release(Item(in));
                Item(in)->used = USE_EMPTY; // silently destroy the item.
            }
        }

        /* items with a return gift */
        if ((nr = npc->npc.give_item) != 0) {
            npc.speak("Here is your %s in exchange.", ItemTemplate(nr)->reference);
            npc.release(Item(in));
            Item(in)->used = USE_EMPTY;
            in = Item::create(nr).nr();
            giver.take(Item(in));
        }

        /* special for riddle givers */
        ar = npc->npc.know_area;
        if (Character(giver.nr()).is_player() && (ar >= RIDDLE_MIN_AREA) && (ar <= RIDDLE_MAX_AREA)) {
            /* is this riddler asking someone else? */
            Character guesser = game().riddles.guesser(npc);
            if (guesser && guesser.nr() != giver.nr()) {
                npc.speak("I'm still riddling %s; please come back later!\n", guesser->name);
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
        npc.speak("I don't take money from you!");
        giver->gold += money;
        npc->gold -= money;
    } else {
        npc.release(Item(in));
        giver.take(Item(in));
        giver.log(1, "%s did not accept the %s.\n", npc->reference, Item(in)->name);
    }

    return 0;
}

int GenericBrain::on_see(Npc npc, Character other) const
{
    int n, idx, indoor1, indoor2;
    int x1, x2, y1, y2, dist, ret, cnt;

    if (other.is_played()) {
        npc->any.awake = minutes(1);
    } else if (!npc.group_active()) {
        return 0;
    }

    if (!npc.sees(other)) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    /* CS, 000209: Check for Ghost Companion seeing his master */
    if (npc->temp == CT_COMPANION && other.nr() == npc->npc_state.master) {
        // happy to see master, timeout reset
        npc->npc_state.no_see_master_time = globals()->ticker + COMPANION_TIMEOUT;
    }

    // special sub driver
    if (npc->npc.special_sub) {
        const NpcSight *sight = npc_sight(npc->npc.special_sub);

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

        for (n = 0; n < ENEMIES; n++) {
            if (npc->npc_state.enemies[n] == idx) {
                npc->attack_cn = other.nr();
                npc->goto_x = 0; // cancel goto (patrol)
                npc->npc_state.job_priority = 2;
                return 1;
            }
        }
    }

    // check if we need to attack him (by group)
    if (npc->npc.attack_groups[0]) {
        for (n = 0; n < ATTACK_GROUPS; n++) {
            if (npc->npc.attack_groups[n] && other->any.group == npc->npc.attack_groups[n]) {
                break;
            }
            if (npc->npc.attack_groups[n] == 65536 &&
                (Character(other.nr()).is_player() || (other->temp == CT_COMPANION))) {
                break;
            }
        }
        if (n == ATTACK_GROUPS) {
            if (npc->npc.keyword == 2 && npc->npc.attack_distance) // attack distance
            {
                dist = max(abs((npc->npc.rest_pos % MAPX) - other->x), abs((npc->npc.rest_pos / MAPX) - other->y));
                if (dist > npc->npc.attack_distance) {
                    return 0; // beyond the attack distance: ignore him
                }
            }
            if (other && npc.make_enemy(other, 0)) {
                npc.say_text(SAY_ENEMY, other->name);
                chlog(npc.nr(), "Added %s to kill list because he's not in my group", other->name);
                return 1;
            }
        }
    }

    // attack with warning
    if (npc->npc.keyword == 1 && other.has(CF_PLAYER) && globals()->ticker > npc->npc_state.stop_time + minutes(2)) {
        x1 = other->x;
        x2 = npc->npc.rest_pos % MAPX;
        y1 = other->y;
        y2 = npc->npc.rest_pos / MAPX;
        dist = abs(x1 - x2) + abs(y1 - y2);
        if (dist <= npc->npc.attack_distance) {
            if (npc.make_enemy(other, 0)) {
                npc.say_text(SAY_ENEMY, other->name);
                chlog(npc.nr(), "Added %s to kill list because he didn't say the password.", other->name);
                return 1;
            }
        } else if (dist <= npc->npc.attack_distance * 2 && npc->npc_state.warn_time + seconds(15) < globals()->ticker) {
            npc.say_text(SAY_WARNING, NULL);
            npc->npc_state.warn_time = globals()->ticker;
            return 1;
        }
    }

    // check if we need to talk to him
    if (!npc->attack_cn && other.has(CF_PLAYER) && npc->npc_state.talked_to[0] && indoor1 == indoor2 &&
        npc->npc_state.greet_time2 < globals()->ticker) {
        for (n = 0; n < TALKED_TO; n++) {
            if (npc->npc_state.talked_to[n] == other.nr()) {
                break;
            }
        }
        if (n == TALKED_TO) {
            if (strcmp(npc->npc.special_command, "#stunspec") == 0) {
                if ((other->kindred & KIN_TEMPLAR) || (other->kindred & KIN_ARCHTEMPLAR) ||
                    ((other->kindred & KIN_SEYAN_DU) && other->skill[SK_STUN][ST_BARE])) {
                    npc.speak("Hello, %s. I'll teach you Immunity, if you bring me the potion from the Skeleton Lord.",
                              other->name);
                } else {
                    npc.speak("Hello, %s. I'll teach you Stun, if you bring me the potion from the Skeleton Lord.",
                              other->name);
                }
            } else if (strcmp(npc->npc.special_command, "#cursespec") == 0) {
                if ((other->kindred & KIN_TEMPLAR) || (other->kindred & KIN_ARCHTEMPLAR) ||
                    ((other->kindred & KIN_SEYAN_DU) && other->skill[SK_STUN][ST_BARE])) {
                    npc.speak("Hi, %s. Bring me a Potion of Life and I'll teach you Surround Hit.", other->name);
                } else {
                    npc.speak("Hi, %s. Bring me a Potion of Life and I'll teach you Curse.", other->name);
                }
            } else {
                // here is message filter, if talking NPC is priest and player char is PURPLE we greet him
                if ((npc->temp == CT_PRIEST) && (other->kindred & KIN_PURPLE)) // priest template is 180
                {
                    npc.speak("Greetings, %s!", other->name);
                } else // if it is not priest or player is not purple we do nothing, NPC will talk as usual
                {
                    npc.say_text(SAY_GREETING, other->name);
                }
            }

            npc->npc_state.talked_to[3] = npc->npc_state.talked_to[2];
            npc->npc_state.talked_to[2] = npc->npc_state.talked_to[1];
            npc->npc_state.talked_to[1] = npc->npc_state.talked_to[0];
            npc->npc_state.talked_to[0] = other.nr();
            npc->npc_state.greet_time2 = globals()->ticker + seconds(30);

            if (npc->npc.special_sub == NSS_UNIQUEWARN) // special proc for unique warning
            {
                cnt = other.count_uniques();

                if (cnt == 1) {
                    npc.speak("I see you have a sword dedicated to the gods. Make good use of it, %s.\n", other->name);
                } else if (cnt > 1) {
                    npc.speak(
                            "I see you have several swords dedicated to the gods. They will get angry if you keep more "
                            "than one, %s.\n",
                            other->name);
                }
            }
        }
    }
    return 0;
}

int GenericBrain::on_died(Npc npc, Character killer) const
{
    if (npc->npc.death_talk && killer.nr()) {
        if (RANDOM(100) < npc->npc.death_talk) {
            npc.say_text(SAY_DEATH, killer->name);
        }
        return 1;
    }
    return 0;
}

int GenericBrain::on_shout(Npc npc, Character shouter, int code, int x, int y) const
{
    if (npc->npc.help_code &&
        npc->npc.help_code == code) // someone called help. If it's our code, we come to the rescue
    {
        npc->any.awake = minutes(1);
        npc->npc_state.shout_pos = XY2M(x, y);
        npc->npc_state.shout_time = globals()->ticker;
        npc.say_text(SAY_RESCUE, shouter->name);

        // cancel current long-term actions:
        npc->goto_x = 0;
        npc->misc_action = 0;

        return 1;
    }

    return 0;
}

int GenericBrain::on_hit_me(Npc npc, Character other) const
{
    if (!npc.sees(other)) {
        return 1;
    }

    if (npc->npc.special_sub == NSS_FLAME || npc->npc.special_sub == NSS_SHIVA) // generic or shiva
    {
        if (npc.make_enemy(other, 1)) {
            npc.say_text(SAY_ENEMY, other->name);
            chlog(npc.nr(), "Added %s to kill list for stepping on trap", other->name);
            return 1;
        }
    }
    return 0;
}

int GenericBrain::can_spell(Character caster, Character target, int spell)
{
    if (caster->a_mana / 1000 < caster.spell_cost(spell)) {
        return 0;
    }
    if (caster->skill[spell][ST_BARE] == 0) {
        return 0;
    }
    if (target->skill[spell][ST_TOTAL] > caster->skill[spell][ST_TOTAL]) {
        return 0;
    }

    return 1;
}

int GenericBrain::quaff_potion(Npc npc, int itemp, int stemp)
{
    int n, in;

    for (auto [slot, it] : npc.spells()) {
        if (it->temp == stemp) {
            return 0; // potion already active
        }
    }
    for (n = 0; n < MAXINV; n++) {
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

/* a panic (attacked by someone invisible) ends */
void GenericBrain::end_panic(Npc npc)
{
    // reset panic mode if expired
    if (npc->npc_state.invisible_attack < globals()->ticker) {
        npc->npc_state.invisible_attack = 0;
    }
}

/* a summoned NPC (die_at) vanishes at its time */
int GenericBrain::self_destruct(Npc npc)
{
    // self destruct
    if (npc->npc.die_at) {
        if (npc->npc.die_at < minutes(15)) // values less than 15 minutes mean it's a value set from the administration
        {                                  // interface and shall wait that long...
            npc->npc.die_at += globals()->ticker;
        }

        if (npc->npc.die_at < globals()->ticker) {
            npc.speak("Free!");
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
int GenericBrain::companion_timeout(Npc npc)
{
    int co;

    // Count down master-no-see timer for player ghost companions
    if (npc->temp == CT_COMPANION && npc->npc.die_at == 0) {
        co = npc->npc_state.master;                                               // master
        if (!Character(co).sane() || Character(co)->player.companion != npc.nr()) // mismatch
        {
            chlog(npc.nr(), "killed for bad master(%d)", co);
            npc.die_as_companion();
            return 1;
        }
        if (globals()->ticker > npc->npc_state.no_see_master_time) {
            Character(co)->luck--;
            chlog(npc.nr(), "Self-destructed because of neglect by %s", Character(co)->name);
            npc.die_as_companion();
            return 1;
        }
    }

    return 0;
}

/* heal ourselves when hurt */
/* a garbage collector donates or destroys what it picked up */
void GenericBrain::dispose_garbage(Npc npc)
{
    int in;

    // donate/destroy the held item if that's our job
    if ((in = npc.hand().item().nr()) != 0 && npc->npc.garbage) {
        if (Item(in)->damage_state || Item(in).has(IF_SHOPDESTROY) || !Item(in).has(IF_DONATE)) {
            Item(in)->used = USE_EMPTY;
            npc.hand().clear();
        } else {
            Item(in)->current_age[0] = 0;
            Item(in)->current_age[1] = 0;
            Item(in)->current_damage = 0;
            god_donate_item(in, npc->npc.garbage);
            npc.hand().clear();
        }
    }

    if ((in = npc->item[39]) != 0 && npc->npc.garbage) {
        if (Item(in)->damage_state || Item(in).has(IF_SHOPDESTROY) || !Item(in).has(IF_DONATE)) {
            Item(in)->used = USE_EMPTY;
            npc.hand().clear();
        } else {
            Item(in)->current_age[0] = 0;
            Item(in)->current_age[1] = 0;
            Item(in)->current_damage = 0;
            god_donate_item(in, npc->npc.garbage);
            npc->item[39] = 0;
        }
    }
}

/* with mana to spare, keep our own spells up */
/* walk, run or sprint by how important the job is */
void GenericBrain::set_pace(Npc npc)
{
    // generic endurance management
    if (npc->npc_state.job_priority > 1 && npc->a_end > 10000) {
        if (npc->mode != 2) {
            npc->mode = 2;
            npc.update();
        }
    } else if (npc->npc_state.job_priority == 1 && npc->a_end > 10000) {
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
int GenericBrain::make_light(Npc npc)
{
    // create light
    if (npc->npc.make_light > npc->npc_state.job_priority && Tile::at(npc->x, npc->y).daylight() < 20 &&
        Tile::at(npc->x, npc->y)->light < 20) {
        if (npc.try_spell(npc, SK_LIGHT)) {
            return 1;
        }
    }

    return 0;
}

/* heal our master */
int GenericBrain::protect_master(Npc npc)
{
    int co;

    // make sure protected character survives
    if ((co = npc->npc_state.master) != 0) {
        if (Character(co)->a_hp < Character(co)->hp[ST_TOTAL] * 600) // he's hurt
        {
            if (npc.try_spell(Character(co), SK_HEAL)) {
                return 1;
            }
        }
    }

    return 0;
}

/* help a friend under attack by magic */
int GenericBrain::help_friend(Npc npc)
{
    int co, cc;

    // help friend
    if ((co = npc->npc_state.friend_hurt) != 0) {
        cc = Character(co)->attack_cn;

        // bless us first if we have enough mana - makes spells more powerful
        if (npc->a_mana > npc.spell_cost(SK_BLESS) * 2 + npc.spell_cost(SK_PROTECT) + npc.spell_cost(SK_ENHANCE)) {
            if (npc.try_spell(npc, SK_BLESS)) {
                return 1;
            }
        }

        if (Character(co)->a_hp < Character(co)->hp[ST_TOTAL] * 600) // he's hurt
        {
            if (npc.try_spell(Character(co), SK_HEAL)) {
                return 1;
            }
        }

        if (!can_spell(Character(co), npc, SK_PROTECT) && npc.try_spell(Character(co), SK_PROTECT)) {
            return 1;
        }
        if (!can_spell(Character(co), npc, SK_ENHANCE) && npc.try_spell(Character(co), SK_ENHANCE)) {
            return 1;
        }
        if (!can_spell(Character(co), npc, SK_BLESS) && npc.try_spell(Character(co), SK_BLESS)) {
            return 1;
        }

        // blast his enemy if our friend is losing and his enemy is our enemy as well
        if (cc && Character(co)->a_hp < Character(co)->hp[ST_TOTAL] * 650 && npc.has_enemy(Character(cc))) {
            if (npc.try_spell(Character(cc), SK_BLAST)) {
                return 1;
            }
        }
        npc->npc_state.friend_hurt = 0;
    }

    return 0;
}

/* potions and spells in a fight */
int GenericBrain::fight_magic(Npc npc)
{
    int co;

    // generic fight-magic managemant
    if ((co = npc->attack_cn) != 0 || npc->npc_state.invisible_attack) // we're fighting
    {
        if (quaff_potion(npc, IT_GREENLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use greenling pot if available
        }
        if (quaff_potion(npc, IT_RATLINGESSENCE, IT_RATLINGEYE)) {
            return 1; // use ratling pot if available
        }
        if (co && (npc->a_hp < npc->hp[ST_TOTAL] * 600 || !RANDOM(10))) // we're losing
        {
            if (npc.try_spell(Character(co), SK_BLAST)) {
                return 1;
            }
        }

        if (fight_spells(npc, Character(co))) {
            return 1;
        }
    }

    return 0;
}

/* attacked by someone invisible: walk somewhere */
int GenericBrain::panic_walk(Npc npc)
{
    // did we panic?
    if (npc->npc_state.invisible_attack && !npc->attack_cn && !npc->goto_x) {
        npc->goto_x = npc->x + 5 - RANDOM(10);
        npc->goto_y = npc->y + 5 - RANDOM(10);
        return 1;
    }

    return 0;
}

/* follow whom we protect */
int GenericBrain::follow(Npc npc)
{
    int co;

    // are we on protect and want to follow our master?
    if (!npc->attack_cn && (co = npc->npc_state.follow_target) != 0 &&
        npc.follow_step(Character(npc->npc_state.follow_target))) {
        if (abs(npc->x - Character(co)->y) + abs(npc->y - Character(co)->y) > 6) {
            npc->npc_state.job_priority = 2;
        } else {
            npc->npc_state.job_priority = 1;
        }
        return 1;
    }

    return 0;
}

/* lights to turn on or off by daylight, garbage to pick up, graves to put flowers on */
int GenericBrain::look_around(Npc npc)
{
    int x, y, in, indoor1, indoor2, in2;

    if (!npc->npc.daylight && !npc->npc.garbage) {
        return 0; // don't scan if we don't use the information anyway
    }
    // save some work. you need to check here if no other work needs to be done!
    if (npc->npc.daylight && npc->misc_action == DR_USE) {
        return 0;
    }
    if (npc->npc.garbage && npc->misc_action == DR_PICKUP) {
        return 0;
    }
    if (npc->npc.garbage && npc->misc_action == DR_USE) {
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

                if (Item(in)->temp == npc->npc.daylight) {
                    if (!Item(in)->active && (globals()->dlight < 200 || indoor2)) {
                        npc->misc_action = DR_USE;
                        npc->misc_target1 = x;
                        npc->misc_target2 = y;
                        npc->goto_x = 0; // cancel goto, which stems probably from patrol
                        npc->npc_state.job_priority = 1;
                        return 1;
                    }

                    if (Item(in)->active && globals()->dlight > 200 && !indoor2) {
                        npc->misc_action = DR_USE;
                        npc->misc_target1 = x;
                        npc->misc_target2 = y;
                        npc->goto_x = 0; // cancel goto, which stems probably from patrol
                        npc->npc_state.job_priority = 1;
                        return 1;
                    }
                }
                if (npc->npc.garbage && indoor1 == indoor2 && Item(in).has(IF_TAKE) &&
                    game().visibility.can_go(npc->x, npc->y, Item(in)->x, Item(in)->y) && npc.sees(Item(in)) &&
                    Item(in)->temp != IT_REDFLOWER) {
                    npc->misc_action = DR_PICKUP;
                    npc->misc_target1 = x;
                    npc->misc_target2 = y;
                    npc->goto_x = 0;
                    npc->npc_state.job_priority = 1;
                    return 1;
                }
                if (npc->npc.garbage && indoor1 == indoor2 && (Item(in)->driver == IDR_TOMB) &&
                    game().visibility.can_go(npc->x, npc->y, Item(in)->x, Item(in)->y) && npc.sees(Item(in))) {
                    if (Tile(XY2M(x, y) + 1).can_enter() && !Tile(XY2M(x, y) + 1)->it) {
                        in2 = Item::create(IT_REDFLOWER).nr();
                        Item(in2)->carried = npc.nr();
                        npc.hand().hold(Item(in2));

                        npc->misc_action = DR_DROP;
                        npc->misc_target1 = x + 1;
                        npc->misc_target2 = y;
                        npc->goto_x = 0;
                        npc->npc_state.job_priority = 1;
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
int GenericBrain::high(Npc npc) const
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

int GenericBrain::relight_candle(Npc npc, int in)
{
    Item candle(in);
    if (globals()->mdtime > 2000) {
        return 0;
    }
    if (npc->npc_state.candle_day >= globals()->mdday) {
        return 0;
    }

    chlog(npc.nr(), "Created new candle, time=%d, day=%d, last day=%d", globals()->mdtime, globals()->mdday,
          npc->npc_state.candle_day);

    npc->npc_state.candle_day = globals()->mdday + 9;

    candle->active = 0;
    if (candle->light[0] != candle->light[1] && candle->x > 0) {
        game().map.add_light(candle->x, candle->y, candle->light[0] - candle->light[1]);
    }

    fx_add_effect(FX_GOODMAGIC, 0, candle->x, candle->y, 0);
    fx_add_effect(FX_SPELLVISUAL, 0, candle->x, candle->y, SPELL_VISUAL_CANDLE);
    npc.show_effect(FX_CASTERMAGIC);
    npc.show_spell_visual(SPELL_VISUAL_PROTECT | SPELL_VISUAL_CASTER); /* silver, the circle and sparks alone */

    npc.speak("Shirak ishagur gorweran dulak!");

    npc->a_mana -= 800 * 1000;

    return 1;
}

int GenericBrain::can_wear(Npc npc, int in)
{
    int m;
    Item item(in);

    if (in & 0x80000000) {
        return 0;
    }

    for (m = 0; m < MAXATTRIB; m++) {
        if (item->attrib[m][IB_REQUIRED] > npc->attrib[m][ST_BARE]) {
            return 0;
        }
    }

    for (m = 0; m < MAXSKILL; m++) {
        if (item->skill[m][IB_REQUIRED] > npc->skill[m][ST_BARE]) {
            return 0;
        }
    }

    if (item->hp[IB_REQUIRED] > npc->hp[ST_BARE]) {
        return 0;
    }

    if (item->end[IB_REQUIRED] > npc->end[ST_BARE]) {
        return 0;
    }

    if (item->mana[IB_REQUIRED] > npc->mana[ST_BARE]) {
        return 0;
    }

    return 1;
}

int GenericBrain::item_value(int in)
{
    int score = 0, n;

    // the attribute bonuses (the original looped to 50, reading past attrib
    // into the item's hp/end/mana/skill fields; fixed 2026-11-24)
    for (n = 0; n < MAXATTRIB; n++) {
        score += Item(in)->attrib[n][IB_WORN] * 5;
    }

    score += Item(in)->value / 10;

    score += Item(in)->weapon[0] * 50;
    score += Item(in)->armor[0] * 50;

    score -= Item(in)->damage_state;

    return score;
}

int GenericBrain::want_item(Npc npc, int in)
{
    if (npc->item[38]) {
        return 0; // hack: dont take more stuff if inventory is almost full
    }
    if (!npc.hand().empty()) {
        chlog(npc.nr(), "have %s in citem", Item(in)->name);
        if (npc.store_held() == -1) {
            npc.hand().item()->used = USE_EMPTY;
            npc.hand().clear();
        }
    }

    if (Item(in)->temp == IT_GREENLINGESSENCE || Item(in)->temp == IT_RATLINGESSENCE) {
        npc.hand().hold(Item(in));
        Item(in)->carried = npc.nr();
        npc.store_held();
        return 1;
    }

    return 0;
}

bool GenericBrain::left_hand_blocked(Npc npc, int n)
{
    return n == WN_LHAND && npc->worn[WN_RHAND] && (Item(npc->worn[WN_RHAND])->placement & PL_TWOHAND);
}

int GenericBrain::free_backpack_slots(Npc npc)
{
    int free = 0;
    for (int n = 0; n < MAXINV; n++) {
        free += !npc->item[n];
    }
    return free;
}

int GenericBrain::equip_item(Npc npc, int in)
{
    int n;

    if (!npc.hand().empty()) {
        chlog(npc.nr(), "have %s in citem", Item(in)->name);
        if (npc.store_held() == -1) {
            npc.hand().item()->used = USE_EMPTY;
            npc.hand().clear();
        }
    }

    for (n = 0; n < MAXWORN; n++) {
        if (!npc->worn[n] || item_value(in) > item_value(npc->worn[n])) {
            if (Item(in).fits_slot(n) && !left_hand_blocked(npc, n)) {
                if (can_wear(npc, in)) {
                    // a two-handed weapon better than the right hand's
                    // also takes the left hand's item off (into the
                    // backpack, if there is room for both)
                    int left = 0;
                    if (n == WN_RHAND && (Item(in)->placement & PL_TWOHAND)) {
                        left = npc->worn[WN_LHAND];
                    }
                    if (left && free_backpack_slots(npc) < (npc->worn[n] ? 2 : 1)) {
                        continue;
                    }

                    chlog(npc.nr(), "now wearing %s", Item(in)->name);

                    if (left) {
                        chlog(npc.nr(), "storing item");
                        npc.hand().hold(Item(left));
                        npc->worn[WN_LHAND] = 0;
                        npc.store_held();
                    }

                    // remove old item if any
                    if (npc->worn[n]) {
                        chlog(npc.nr(), "storing item");
                        npc.hand().hold(Item(npc->worn[n]));
                        if (npc.store_held() == -1) {
                            npc.hand().clear(); // it stays worn, not in the hand as well
                            return 0;           // stop looting if our backpack is full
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

int GenericBrain::loot_grave(Npc npc, int in)
{
    int co;

    if (abs(npc->x - Item(in)->x) + abs(npc->y - Item(in)->y) > 1 ||
        drv_dcoor2dir(Item(in)->x - npc->x, Item(in)->y - npc->y) != npc->dir) {
        npc->misc_action = DR_USE;
        npc->misc_target1 = Item(in)->x;
        npc->misc_target2 = Item(in)->y;
        return 1;
    }

    co = TombData(Item(in)).body();

    for (auto [slot, it] : Character(co).worn()) {
        if (equip_item(npc, it.nr())) {
            chlog(npc.nr(), "got %s from %s's grave", it->name, Character(co)->name);
            Character(co)->worn[slot] = 0;
            return 1;
        }
    }
    for (auto [slot, it] : Character(co).inventory()) {
        if (equip_item(npc, it.nr())) {
            chlog(npc.nr(), "got %s from %s's grave", it->name, Character(co)->name);
            Character(co)->item[slot] = 0;
            return 1;
        }
        if (want_item(npc, it.nr())) {
            chlog(npc.nr(), "got %s from %s's grave", it->name, Character(co)->name);
            Character(co)->item[slot] = 0;
            return 1;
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

int GenericBrain::searched_grave(Npc npc, int in)
{
    /* the graves searched, newest first */
    for (int seen : npc->npc_state.graves_seen) {
        if (seen == in) {
            return 1;
        }
    }

    return 0;
}

void GenericBrain::remember_grave(Npc npc, int in)
{
    int (&seen)[40] = npc->npc_state.graves_seen;

    memmove(seen + 1, seen, sizeof(seen) - sizeof(int));
    seen[0] = in;
}

int GenericBrain::find_grave(Npc npc)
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
void GenericBrain::count_frustration(Npc npc)
{
    if (npc->last_action == ERR_SUCCESS) {
        npc->npc_state.frustration = 0; // reset frust with successful action
    } else if (npc->last_action == ERR_FAILED) {
        npc->npc_state.frustration++; // increase frust with failed action
    }
}

/* evil NPCs loot graves when the gods allow it */
int GenericBrain::loot_graves(Npc npc)
{
    // are we supposed to loot graves?
    if (npc->alignment < 0 && (globals()->flags & GF_LOOTING) &&
        ((npc.nr() & 15) == (globals()->ticker & 15) || npc.has(CF_ISLOOTING)) && npc->temp != CT_COMPANION) {
        if (find_grave(npc)) {
            return 1;
        }
    }

    return 0;
}

/* go where someone shouted for help (our help code) */
int GenericBrain::answer_shout(Npc npc)
{
    int m;

    // did someone call help? - high prio
    if (npc->npc_state.shout_time && npc->npc_state.shout_time + minutes(2) > globals()->ticker &&
        npc->npc_state.shout_pos) {
        m = npc->npc_state.shout_pos;
        npc->goto_x = m % MAPX + frust_x(globals()->ticker);
        npc->goto_y = m / MAPX + frust_y(globals()->ticker);
        npc->npc_state.job_priority = 2;
        return 1;
    }

    return 0;
}

/* go where we last saw an enemy, for 30 seconds */
int GenericBrain::seek_enemy(Npc npc)
{
    int m;

    // go to last known enemy position and stay there for up to 30 seconds
    if (npc->npc_state.enemy_pos_time && npc->npc_state.enemy_pos_time + seconds(30) > globals()->ticker) {
        m = npc->npc_state.enemy_pos;
        npc->goto_x = m % MAPX + frust_x(npc->npc_state.frustration);
        npc->goto_y = m / MAPX + frust_y(npc->npc_state.frustration);
        return 1;
    }

    return 0;
}

/* hurt: rest */
int GenericBrain::rest_when_hurt(Npc npc)
{
    if (npc->a_hp < npc->hp[ST_TOTAL] * 750) // we're hurt: rest
    {
        return 1;
    }

    return 0;
}

/* close our doors when nobody stands in or next to them */
int GenericBrain::close_doors(Npc npc)
{
    int n, m, in;

    for (n = 0; n < DOORS_TO_CLOSE; n++) // close door, medium prio
    {
        if ((m = npc->npc.doors_to_close[n]) != 0) {
            // check if the door is free:
            if (!Tile(m)->ch && !Tile(m)->to_ch && !Tile(m + 1)->ch && !Tile(m + 1)->to_ch && !Tile(m - 1)->ch &&
                !Tile(m - 1)->to_ch && !Tile(m + MAPX)->ch && !Tile(m + MAPX)->to_ch && !Tile(m - MAPX)->ch &&
                !Tile(m - MAPX)->to_ch) {
                in = Tile(m)->it;
                if (in && Item(in)->active) {
                    npc->misc_action = DR_USE;
                    npc->misc_target1 = m % MAPX;
                    npc->misc_target2 = m / MAPX;
                    npc->npc_state.job_priority = 1;
                    return 1;
                }
            }
        }
    }

    return 0;
}

/* keep our lights burning */
int GenericBrain::light_lamps(Npc npc)
{
    int n, m, in;

    for (n = 0; n < LIGHTS_TO_KEEP; n++) // activate light, medium prio
    {
        if ((m = npc->npc.lights_to_keep[n]) != 0 && m < MAPX * MAPY) {
            in = Tile(m)->it;
            if (in && !Item(in)->active) {
                npc->misc_action = DR_USE;
                npc->misc_target1 = m % MAPX;
                npc->misc_target2 = m / MAPX;
                npc->npc_state.job_priority = 1;
                return 1;
            }
        }
    }

    return 0;
}

/* walk from patrol stop to patrol stop, resting at each */
int GenericBrain::patrol(Npc npc)
{
    int n, x, y, m;

    if (npc->npc.patrol_stops[0]) // patrol, low
    {
        n = npc->npc_state.next_stop;
        if (n < 0 || n >= PATROL_STOPS) {
            npc->npc_state.next_stop = n = 0;
        }

        if (npc->npc.rest_time > globals()->ticker) {
            return 1;
        }

        m = npc->npc.patrol_stops[n];
        x = m % MAPX + frust_x(npc->npc_state.frustration);
        y = m / MAPX + frust_y(npc->npc_state.frustration);
        if (npc->npc_state.frustration > 20 || abs(npc->x - x) + abs(npc->y - y) < 4) {
            if (npc->npc_state.frustration <= 20) {
                if (npc->npc.patrol_rest) {
                    npc->npc.rest_time = globals()->ticker + npc->npc.patrol_rest;
                }
            }

            n++;
            if (n >= PATROL_STOPS) {
                n = 0;
            }
            if (npc->npc.patrol_stops[n] == 0) {
                n = 0;
            }

            npc->npc_state.next_stop = n;
            npc->npc_state.frustration = 0;

            return 1;
        }
        npc->goto_x = x;
        npc->goto_y = y;
        npc->npc_state.job_priority = 0;
        return 1;
    }

    return 0;
}

/* walk about at random, maybe not too far from the resting position */
int GenericBrain::random_walk(Npc npc)
{
    int x, y, panic;

    if (npc->npc.random_walk) //random walk, low
    {
        npc->npc_state.job_priority = 0;
        if (npc->npc_state.elapsed < 1) {
            npc->npc_state.elapsed = npc->npc.random_walk;

            for (panic = 0; panic < 5; panic++) {
                x = npc->x - 5 + RANDOM(11);
                y = npc->y - 5 + RANDOM(11);

                if (x < 1 || x >= MAPX || y < 1 || y >= MAPY) {
                    continue;
                }

                if (npc->npc.random_walk_distance) // too far away from origin?
                {
                    int xo, yo;

                    xo = npc->npc.rest_pos % MAPX;
                    yo = npc->npc.rest_pos / MAPX;

                    if (abs(x - xo) + abs(y - yo) > npc->npc.random_walk_distance) {
                        if (Tile::at(xo, yo).can_enter()) {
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
                        } else if (Tile(XY2M(xo, yo) + MAPX).can_enter()) {
                            npc->goto_x = xo;
                            npc->goto_y = yo + 1;
                            return 1;
                        } else if (Tile(XY2M(xo, yo) - MAPX).can_enter()) {
                            npc->goto_x = xo;
                            npc->goto_y = yo - 1;
                            return 1;
                        } else {
                            continue;
                        }
                    }
                }

                if (!Tile::at(x, y).can_enter()) {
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
            npc->npc_state.elapsed--;
        }

        return 1;
    }

    return 0;
}

/* go to our resting position and face its direction */
int GenericBrain::go_to_rest(Npc npc)
{
    int x, y, m;

    if (npc->npc.rest_pos) // resting position, lowest prio
    {
        m = npc->npc.rest_pos;
        x = m % MAPX + frust_x(npc->npc_state.frustration);
        y = m / MAPX + frust_y(npc->npc_state.frustration);

        npc->npc_state.job_priority = 0;
        if (npc->x != x || npc->y != y) {
            npc->goto_x = x;
            npc->goto_y = y;
            return 1;
        }

        if (npc->dir != npc->npc.rest_dir) {
            npc->misc_action = DR_TURN;

            switch (npc->npc.rest_dir) {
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
void GenericBrain::forget_greetings(Npc npc)
{
    int n;

    // reset talked-to list
    if (npc->npc_state.greet_time + minutes(5) < globals()->ticker) {
        if (npc->npc_state.talked_to[0]) {
            for (n = 0; n < TALKED_TO; n++) {
                npc->npc_state.talked_to[0] = 1; // hope we never have a character nr 1!
            }
        }
        npc->npc_state.greet_time = globals()->ticker;
    }
}

/* Shiva (NSS_SHIVA): with mana to spare and few of its monsters about, it relights a candle or summons a monster per unlit one */
void GenericBrain::shiva_summons(Npc npc)
{
    int n, m, in, co;

    // special sub-proc for Shiva (black stronghold mage)
    if (npc->npc.special_sub == NSS_SHIVA && npc->a_mana > npc->mana[ST_TOTAL] * 900) {
        for (n = 1, m = 0; n < MAXCHARS; n++) {
            if (Character(n)->used != USE_ACTIVE) {
                continue;
            }
            if (Character(n).has(CF_BODY | CF_RESPAWN)) {
                continue;
            }
            if (Character(n)->any.group == 27) {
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
                        npc.speak("create char (%d)", m);
                        break;
                    }
                    if (!Character(co).place_near(452, 345)) {
                        npc.speak("drop char (%d)", m);
                        Character(co).destroy_items();
                        Character(co)->used = USE_EMPTY;
                        break;
                    }
                    Character(co).show_effect(FX_GOODMAGIC);
                    Character(co).show_spell_visual(SPELL_VISUAL_GHOST); /* as a new ghost companion */
                }
                npc.show_effect(FX_CASTERMAGIC);
                npc.show_spell_visual(SPELL_VISUAL_GHOST | SPELL_VISUAL_CASTER);
                npc.speak("Khuzak gurawin duskar!");
                npc->a_mana -= n * 100 * 1000;
                chlog(npc.nr(), "created %d new monsters", n);
            }
        }
        npc->a_mana -= 100 * 1000;
    }
}

/* when the NPC has nothing to do: the first step that finds something
   ends the search */
void GenericBrain::low(Npc npc) const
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
