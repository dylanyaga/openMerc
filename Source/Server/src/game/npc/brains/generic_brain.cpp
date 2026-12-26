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
 * The generic NPC AI (game/npc/brains/generic_brain.h): what it does when
 * something happens (on_...), what it checks every tick (high) and what it
 * does when it has nothing to do (low). What it keeps of an NPC between two
 * ticks: npc_state (Common/char_layout.h).
 */
#include <algorithm>
#include <stdlib.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/world/calendar.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/quests/quest_view.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/driver.h"
#include "game/npc/looting.h"
#include "game/npc/npc.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/npc/frust.h"

// ----------------------------------------------------------------------
// what happens to it or before its eyes
// ----------------------------------------------------------------------

namespace {

/* the enemy is on its kill list from now on, and hears it; why: for the log. false: no (npc.make_enemy) or it was on it */
bool turn_against(Npc npc, Character enemy, bool always, const char *why)
{
    if (!npc.make_enemy(enemy, always)) {
        return false;
    }
    npc.say_text(SAY_ENEMY, enemy->name);
    chlog(npc.nr(), "Added %s to kill list %s", enemy->name, why);
    return true;
}

/* Skua sends an innocent a shadow that fights the attacker for two minutes; false: there is no room for one more */
bool call_peacekeeper(Npc npc, Character attacker)
{
    npc.speak("Skua! Protect the innocent! Send me a Peacekeeper!");
    npc.show_spell_visual(SPELL_VISUAL_SKUA_GRACE);
    npc->npc_state.god_call_time = globals()->ticker + minutes(1);

    const Character keeper = Character::create(CT_PEACEKEEPER, 1);
    if (!keeper) {
        return false;
    }
    keeper->temp = CT_COMPANION;
    keeper->any.group = npc.own_group();
    keeper->npc.help_group = npc.own_group();

    /* it fights nobody but the attacker, and does not walk about */
    keeper->npc.fight_mode = 0;
    keeper->npc_state.frustration = 0;
    keeper->npc.attack_groups[0] = 0;
    keeper->npc_state.enemies[0] = attacker.marked_nr();
    keeper->npc_state.master = npc.nr();
    keeper->npc.die_at = globals()->ticker + minutes(2);
    keeper->npc_state.god_call_time = globals()->ticker + minutes(1); /* it calls no more than one itself */

    copy_text(keeper->name, "Shadow of Peace");
    copy_text(keeper->reference, "Shadow of Peace");
    copy_text(keeper->description, "You see a Shadow of Peace.");

    if (keeper.place_or_discard(attacker->x, attacker->y)) {
        keeper.show_spell_visual(SPELL_VISUAL_SKUA_SUMMON);
    }
    return true;
}

/* somebody hit it or tried to: it calls the god or its friends if it has to, and fights back */
void attacked(Npc npc, Character attacker)
{
    npc->any.awake = minutes(1);

    if (attacker && attacker.has(CF_PLAYER) && npc.has(CF_INNOCENT) &&
        (strcmp(npc->name, "Peacekeeper") || npc->a_hp < npc->hp[ST_TOTAL] * 500) &&
        npc->npc_state.god_call_time < globals()->ticker && !call_peacekeeper(npc, attacker)) {
        return;
    }

    if (npc->alignment > 1000 && npc->npc_state.god_call_time < globals()->ticker &&
        npc->a_mana < npc->mana[ST_TOTAL] * 333) {
        npc.speak("Skua! Help me!");
        npc->npc_state.god_call_time = globals()->ticker + minutes(2);
        npc.refill(MANA);
        npc.show_spell_visual(SPELL_VISUAL_SKUA_GRACE);
    }

    /* below two thirds of its hitpoints it shouts for help, once a minute */
    if (npc->npc.shout_code && npc->a_hp < npc->hp[ST_TOTAL] * 666 &&
        npc->npc_state.shout_time + minutes(1) < globals()->ticker) {
        npc->npc_state.shout_pos = 0;
        npc->npc_state.shout_time = globals()->ticker;
        npc.say_text(SAY_GUARD_SHOUT, attacker->name);
        npc.call_for_help();
    }

    if (!npc.sees(attacker)) {
        npc->npc_state.invisible_attack = globals()->ticker + seconds(30);
    } else {
        turn_against(npc, attacker, true, "for attacking me");
    }
}

/* true: the dead one was its enemy, and is off its list */
bool enemy_died(Npc npc, Character killer, Character victim)
{
    if (npc->attack_cn == victim.nr()) {
        npc->attack_cn = 0;
    }
    npc->npc_state.enemy_pos = npc->npc_state.enemy_pos_time = npc->npc_state.invisible_attack = 0;

    for (int n = 0; n < ENEMIES; n++) {
        if (npc->npc_state.enemies[n] == victim.marked_nr()) {
            if (killer == npc) {
                npc.say_text(SAY_KILL, victim->name);
            }
            npc->npc_state.enemies[n] = 0;
            return true;
        }
    }
    return false;
}

/* it prevents fights (fight_mode > 0: by going for the worse of the two, < 0: for the better one) */
void stop_fight(Npc npc, Character attacker, Character victim)
{
    const bool attacker_is_worse = attacker->alignment - 50 <= victim->alignment;
    const bool against_attacker = attacker_is_worse == (npc->npc.fight_mode > 0);
    const Character enemy = against_attacker ? attacker : victim, other = against_attacker ? victim : attacker;

    if (npc.make_enemy(enemy, 1)) {
        npc.say_text(SAY_ENEMY, enemy->name);
        chlog(npc.nr(), "Added %s to kill list for attacking %s (prevent fight)", enemy->name, other->name);
    }
}

/* one of the two fighting is under its protection: the other becomes its enemy */
void protect(Npc npc, Character guarded, Character attacker, Character victim, const char *why)
{
    const bool was_attacked = guarded == victim;
    const Character enemy = was_attacked ? attacker : victim;

    if (npc.make_enemy(enemy, 1)) {
        npc.say_text(SAY_ENEMY, enemy->name);
        chlog(npc.nr(), "Added %s to kill list for %s %s (%s)", enemy->name,
              was_attacked ? "attacking" : "being attacked by", guarded->name, why);
    }
    if (!npc->npc_state.friend_hurt) {
        npc->npc_state.friend_hurt = guarded.nr();
    }
}

/* it saw one attack the other; true: that is all it needs to know of the two */
bool saw_attack(Npc npc, Character attacker, Character victim)
{
    npc->any.awake = minutes(1);

    if (!npc.sees(victim) || !npc.sees(attacker)) {
        return true;
    }
    if (npc->npc.fight_mode) {
        stop_fight(npc, attacker, victim);
        return true;
    }

    for (Character c : {victim, attacker}) {
        if (npc->npc.protect_template && c->temp == npc->npc.protect_template) {
            protect(npc, c, attacker, victim, "protect char");
        }
    }
    for (Character c : {victim, attacker}) {
        if (npc->npc_state.master && c.nr() == npc->npc_state.master) {
            protect(npc, c, attacker, victim, "protect char");
        }
    }
    for (Character c : {victim, attacker}) {
        if (npc->npc.help_group && c->any.group == npc->npc.help_group) {
            protect(npc, c, attacker, victim, "protect group");
        }
    }
    for (Character c : {victim, attacker}) { /* its own ghost companion */
        if (c->temp == CT_COMPANION && c->npc_state.master == npc.nr() && !npc->npc_state.friend_hurt) {
            npc->npc_state.friend_hurt = c.nr();
        }
    }
    return false;
}

/* the two stand both in a house or both outside */
bool both_in_or_out(Tile a, Tile b)
{
    return a.has(MF_INDOORS) == b.has(MF_INDOORS);
}

/* somebody on its kill list came into sight: it attacks him, unless it fights already */
bool goes_for_known_enemy(Npc npc, Character other)
{
    if (npc->attack_cn || !npc.has_enemy(other)) {
        return false;
    }
    npc->attack_cn = other.nr();
    npc->goto_x = 0; /* no more patrol */
    npc->npc_state.job_priority = 2;
    return true;
}

/* it attacks everybody but certain groups, and this one is in none of them */
bool is_stranger(Npc npc, Character other)
{
    if (!npc->npc.attack_groups[0]) {
        return false;
    }
    return std::ranges::none_of(npc->npc.attack_groups, [&](int group) {
        return group && (other->any.group == group ||
                         (group == OWN_GROUPS && (other.is_player() || other->temp == CT_COMPANION)));
    });
}

/* he should say the password: near its place it attacks him, a little farther away it warns him. true: it did one */
bool challenge(Npc npc, Character other)
{
    const Tile post(npc->npc.rest_pos);
    const int dist = abs(other->x - post.x()) + abs(other->y - post.y());

    if (dist <= npc->npc.attack_distance) {
        return turn_against(npc, other, false, "because he didn't say the password.");
    }
    if (dist <= npc->npc.attack_distance * 2 && npc->npc_state.warn_time + seconds(15) < globals()->ticker) {
        npc.say_text(SAY_WARNING, NULL);
        npc->npc_state.warn_time = globals()->ticker;
        return true;
    }
    return false;
}

/* he has rare weapons, of which nobody should have more than one */
void warn_of_uniques(Npc npc, Character other)
{
    const int count = other.count_uniques();

    if (count == 1) {
        npc.speak("I see you have a sword dedicated to the gods. Make good use of it, %s.\n", other->name);
    } else if (count > 1) {
        npc.speak("I see you have several swords dedicated to the gods. They will get angry if you keep more "
                  "than one, %s.\n",
                  other->name);
    }
}

/* it greets a player it has not talked to lately, one in half a minute (nobody at all if its list starts with 0) */
void greet(Npc npc, Character other)
{
    if (npc->attack_cn || !other.has(CF_PLAYER) || !npc->npc_state.talked_to[0] ||
        !both_in_or_out(Tile(npc.pos()), Tile(other.pos())) || npc->npc_state.greet_time2 >= globals()->ticker ||
        std::ranges::count(npc->npc_state.talked_to, other.nr())) {
        return;
    }

    if (npc->temp == CT_PRIEST && (other->kindred & KIN_PURPLE)) {
        npc.speak("Greetings, %s!", other->name); /* what it has to say is for the followers of Skua */
    } else {
        npc.say_text(SAY_GREETING, other->name);
    }
    std::shift_right(std::begin(npc->npc_state.talked_to), std::end(npc->npc_state.talked_to), 1);
    npc->npc_state.talked_to[0] = other.nr();
    npc->npc_state.greet_time2 = globals()->ticker + seconds(30);

    if (npc->npc.special_sub == NSS_UNIQUEWARN) {
        warn_of_uniques(npc, other);
    }
}

/* back to the giver with what he gave */
void give_back(Npc npc, Character giver, Item it)
{
    npc.release(it);
    giver.receive(it);
}

/* the thing it wants: it keeps it or gives its gift for it, and a riddler begins to ask */
void take_wanted(Npc npc, Character giver, Item it)
{
    const ItemTemplate gift(npc->npc.give_item);
    const bool asks = giver.is_player() && is_riddler(npc);

    npc.speak("Thank you %s. That's the %s I wanted.", giver->name, it->reference);
    if (const Character guesser = asks ? game().riddles.guesser(npc) : Character(); guesser && guesser != giver) {
        npc.speak("I'm still riddling %s; please come back later!\n", guesser->name);
        give_back(npc, giver, it);
        return;
    }
    if (gift || asks) { /* everybody else keeps it */
        npc.use_up(it);
    }
    if (gift) {
        npc.speak("Here is your %s in exchange.", gift->reference);
        giver.receive(Item::create_or_log(gift.nr(), "a gift in exchange"));
    }
    if (asks) {
        game().riddles.pose(npc, giver);
    }
}

} // namespace

int GenericBrain::on_got_hit(Npc npc, Character attacker, int) const
{
    attacked(npc, attacker);
    return 1;
}

int GenericBrain::on_got_miss(Npc npc, Character attacker) const
{
    attacked(npc, attacker);
    return 1;
}

int GenericBrain::on_did_kill(Npc npc, Character victim) const
{
    return enemy_died(npc, npc, victim);
}

int GenericBrain::on_see_kill(Npc npc, Character killer, Character victim) const
{
    return enemy_died(npc, killer, victim);
}

int GenericBrain::on_see_hit(Npc npc, Character attacker, Character victim) const
{
    return saw_attack(npc, attacker, victim) || on_see(npc, attacker) || on_see(npc, victim);
}

int GenericBrain::on_see_miss(Npc npc, Character attacker, Character victim) const
{
    return on_see_hit(npc, attacker, victim);
}

int GenericBrain::on_give(Npc npc, Character giver, int in, int money) const
{
    const Item it(in);

    if (giver.is_played()) {
        npc->any.awake = minutes(1);
    } else if (!npc.group_active()) {
        return 0;
    }

    if (it && quest_wants(giver, npc, it->temp)) { /* it is handed in there, with the whole quest */
        give_back(npc, giver, it);
    } else if (it && npc->npc.want_item == it->temp) {
        take_wanted(npc, giver, it);
    } else if (!it && money) {
        npc.speak("I don't take money from you!");
        giver->gold += money;
        npc->gold -= money;
    } else {
        give_back(npc, giver, it);
        giver.log(1, "%s did not accept the %s.\n", npc->reference, it->name);
    }
    return 0;
}

int GenericBrain::on_see(Npc npc, Character other) const
{
    if (other.is_played()) {
        npc->any.awake = minutes(1);
    } else if (!npc.group_active()) {
        return 0;
    }

    if (!npc.sees(other)) {
        return 1;
    }
    if (npc->temp == CT_COMPANION && other.nr() == npc->npc_state.master) {
        npc->npc_state.no_see_master_time = globals()->ticker + COMPANION_TIMEOUT; /* it is not neglected */
    }

    if (const NpcSight *sight = npc->npc.special_sub ? npc_sight(npc->npc.special_sub) : nullptr;
        sight && sight->see(npc, other)) {
        return 1;
    }
    if (goes_for_known_enemy(npc, other)) {
        return 1;
    }
    if (is_stranger(npc, other)) {
        const Tile post(npc->npc.rest_pos);

        if (npc->npc.keyword == 2 && npc->npc.attack_distance &&
            max(abs(post.x() - other->x), abs(post.y() - other->y)) > npc->npc.attack_distance) {
            return 0; /* too far from its place: it doesn't care */
        }
        if (turn_against(npc, other, false, "because he's not in my group")) {
            return 1;
        }
    }
    if (npc->npc.keyword == 1 && other.has(CF_PLAYER) && globals()->ticker > npc->npc_state.stop_time + minutes(2) &&
        challenge(npc, other)) {
        return 1;
    }
    greet(npc, other);
    return 0;
}

int GenericBrain::on_died(Npc npc, Character killer) const
{
    if (!npc->npc.death_talk || !killer) {
        return 0;
    }
    if (RANDOM(100) < npc->npc.death_talk) {
        npc.say_text(SAY_DEATH, killer->name);
    }
    return 1;
}

/* somebody called for help: if it is its own code, it comes and drops what it does */
int GenericBrain::on_shout(Npc npc, Character shouter, int code, int x, int y) const
{
    if (!npc->npc.help_code || npc->npc.help_code != code) {
        return 0;
    }
    npc->any.awake = minutes(1);
    npc->npc_state.shout_pos = XY2M(x, y);
    npc->npc_state.shout_time = globals()->ticker;
    npc.say_text(SAY_RESCUE, shouter->name);
    npc->goto_x = 0;
    npc->misc_action = 0;
    return 1;
}

int GenericBrain::on_hit_me(Npc npc, Character other) const
{
    if (!npc.sees(other)) {
        return 1;
    }
    return (npc->npc.special_sub == NSS_FLAME || npc->npc.special_sub == NSS_SHIVA) &&
           turn_against(npc, other, true, "for stepping on trap");
}

// ----------------------------------------------------------------------
// high(): what it checks in every tick
// ----------------------------------------------------------------------

namespace {

/* it goes to the tile to do something there (DR_USE, DR_PICKUP, DR_DROP); a walk it was on (its patrol) ends */
void set_out(Npc npc, int what, Tile where)
{
    npc->misc_action = what;
    npc->misc_target1 = where.x();
    npc->misc_target2 = where.y();
    npc->goto_x = 0;
    npc->npc_state.job_priority = 1;
}

/* the caster knows the spell, has the mana, and is no worse at it than the target */
bool can_spell(Character caster, Character target, int spell)
{
    return caster->a_mana / 1000 >= caster.spell_cost(spell) && caster->skill[spell][ST_BARE] != 0 &&
           target->skill[spell][ST_TOTAL] <= caster->skill[spell][ST_TOTAL];
}

/* it uses a potion of this template, if it has one and its spell does not last yet */
bool quaff(Npc npc, int potion, int spell)
{
    if (npc.has_spell(spell)) {
        return false;
    }
    for (auto [slot, it] : npc.inventory()) {
        if (it->temp == potion) {
            game().map.area_log(npc, Character(), npc->x, npc->y, 1, "The %s uses a %s.\n", npc->name, it->name);
            it.use(npc, true);
            return true;
        }
    }
    return false;
}

/* a summoned NPC (die_at) vanishes at its time */
bool self_destruct(Npc npc)
{
    if (!npc->npc.die_at) {
        return false;
    }
    if (npc->npc.die_at < minutes(15)) { /* set by hand: so long from now, not a time */
        npc->npc.die_at += globals()->ticker;
    }
    if (npc->npc.die_at >= globals()->ticker) {
        return false;
    }
    npc.speak("Free!");
    npc.destroy_items();
    game().map.remove(npc);
    npc->used = USE_EMPTY;
    npc.forget_as_enemy();
    return true;
}

/* a ghost companion dies with a wrong master, or when its master neglects it */
bool companion_timeout(Npc npc)
{
    if (npc->temp != CT_COMPANION || npc->npc.die_at != 0) {
        return false;
    }

    const Character master(npc->npc_state.master);

    if (!master.sane() || master->player.companion != npc.nr()) {
        chlog(npc.nr(), "killed for bad master(%d)", master.nr());
    } else if (globals()->ticker > npc->npc_state.no_see_master_time) {
        master->luck--;
        chlog(npc.nr(), "Self-destructed because of neglect by %s", master->name);
    } else {
        return false;
    }
    npc.die_as_companion();
    return true;
}

/* a garbage collector donates or destroys what it picked up: what is in its hand and, picked up with the rest full, in
   the last slot */
void dispose_garbage(Npc npc)
{
    if (!npc->npc.garbage) {
        return;
    }

    const Item held = npc.hand().item(), last((int)npc->item[MAXINV - 1]);
    const auto dispose = [&npc](Item it) {
        if (it->damage_state || it.has(IF_SHOPDESTROY) || !it.has(IF_DONATE)) {
            it->used = USE_EMPTY;
            return;
        }
        it->current_age[0] = 0;
        it->current_age[1] = 0;
        it->current_damage = 0;
        god_donate_item(it, npc->npc.garbage);
    };

    if (held) {
        npc.hand().clear();
        dispose(held);
    }
    if (last) {
        npc->item[MAXINV - 1] = 0;
        dispose(last);
    }
}

/* walk, run or sprint by how important the job is */
void set_pace(Npc npc)
{
    const int pace = npc->a_end > 10000 ? std::clamp((int)npc->npc_state.job_priority, 0, 2) : 0;

    if (npc->mode != pace) {
        npc->mode = pace;
        npc.update();
    }
}

/* light up the dark */
bool make_light(Npc npc)
{
    const Tile here(npc.pos());

    return npc->npc.make_light > npc->npc_state.job_priority && here.daylight() < 20 && here->light < 20 &&
           npc.try_spell(npc, SK_LIGHT);
}

/* whom it protects has less than 60 % of his hitpoints: heal him */
bool heal_other(Npc npc, Character other)
{
    return other->a_hp < other->hp[ST_TOTAL] * 600 && npc.try_spell(other, SK_HEAL);
}

bool protect_master(Npc npc)
{
    const Character master(npc->npc_state.master);

    return master && heal_other(npc, master);
}

/* a friend was attacked: it helps him with magic, one spell in each tick */
bool help_friend(Npc npc)
{
    const Character comrade(npc->npc_state.friend_hurt);

    if (!comrade) {
        return false;
    }
    const Character enemy(comrade->attack_cn);

    /* itself first, with enough mana for all: it makes the other spells stronger */
    if (npc->a_mana >
                to_milli(npc.spell_cost(SK_BLESS) * 2 + npc.spell_cost(SK_PROTECT) + npc.spell_cost(SK_ENHANCE)) &&
        npc.try_spell(npc, SK_BLESS)) {
        return true;
    }
    if (heal_other(npc, comrade)) {
        return true;
    }
    for (int spell : {SK_PROTECT, SK_ENHANCE, SK_BLESS}) {
        if (!can_spell(comrade, npc, spell) && npc.try_spell(comrade, spell)) {
            return true;
        }
    }
    /* he is losing, and his enemy is its own as well */
    if (enemy && comrade->a_hp < comrade->hp[ST_TOTAL] * 650 && npc.has_enemy(enemy) &&
        npc.try_spell(enemy, SK_BLAST)) {
        return true;
    }
    npc->npc_state.friend_hurt = 0;
    return false;
}

/* attacked by someone invisible: walk somewhere */
bool panic_walk(Npc npc)
{
    if (!npc->npc_state.invisible_attack || npc->attack_cn || npc->goto_x) {
        return false;
    }
    npc->goto_x = npc->x + 5 - RANDOM(10);
    npc->goto_y = npc->y + 5 - RANDOM(10);
    return true;
}

/* follow whom we protect */
bool follow(Npc npc)
{
    const Character leader(npc->npc_state.follow_target);

    if (npc->attack_cn || !leader || !npc.follow_step(leader)) {
        return false;
    }
    npc->npc_state.job_priority = abs(npc->x - leader->x) + abs(npc->y - leader->y) > 6 ? 2 : 1;
    return true;
}

/* a lamp it looks after: on at night and in houses, off outside by day. true: it goes to switch it */
bool tend_lamp(Npc npc, Item lamp, Tile where)
{
    const bool indoors = where.has(MF_INDOORS);
    const bool wrong = lamp->active ? globals()->dlight > 200 && !indoors : globals()->dlight < 200 || indoors;

    if (wrong) {
        set_out(npc, DR_USE, where);
    }
    return wrong;
}

/* what lies about and it can reach goes away */
bool collect_garbage(Npc npc, Item it, Tile where)
{
    if (!it.has(IF_TAKE) || it->temp == IT_REDFLOWER) {
        return false;
    }
    set_out(npc, DR_PICKUP, where);
    return true;
}

/* a flower beside a grave that has none; stop: it could not be made, and it looks no further */
bool honour_grave(Npc npc, Item it, Tile where, bool &stop)
{
    const Tile beside(where.nr() + 1);

    if (it->driver != IDR_TOMB || !beside.can_enter() || beside->it) {
        return false;
    }
    const Item flower = Item::create_or_log(IT_REDFLOWER, "a flower for a grave");
    if (!flower) {
        stop = true;
        return false;
    }
    flower->carried = npc.nr();
    npc.hand().hold(flower);
    set_out(npc, DR_DROP, beside);
    return true;
}

/* lamps to switch, garbage to pick up, graves to put flowers on: the first within 8 tiles */
bool look_around(Npc npc)
{
    if (!npc->npc.daylight && !npc->npc.garbage) {
        return false;
    }
    if (npc->misc_action == DR_USE || (npc->npc.garbage && npc->misc_action == DR_PICKUP)) {
        return false; /* it is at it */
    }

    bool stop = false;
    for (int y = max(npc->y - 8, 1); y < min(npc->y + 8, MAPY - 1) && !stop; y++) {
        for (int x = max(npc->x - 8, 1); x < min(npc->x + 8, MAPX - 1) && !stop; x++) {
            const Tile where = Tile::at(x, y);
            const Item it = where.item();

            if (!it) {
                continue;
            }
            if (npc->npc.daylight && it->temp == npc->npc.daylight && tend_lamp(npc, it, where)) {
                return true;
            }
            if (npc->npc.garbage && (it.has(IF_TAKE) || it->driver == IDR_TOMB) &&
                both_in_or_out(Tile(npc.pos()), where) && game().visibility.can_go(npc->x, npc->y, it->x, it->y) &&
                npc.sees(it) && (collect_garbage(npc, it, where) || honour_grave(npc, it, where, stop))) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

/* potions and spells in a fight */
bool GenericBrain::fight_magic(Npc npc)
{
    const Character enemy(npc->attack_cn);

    if (!enemy && !npc->npc_state.invisible_attack) {
        return false;
    }
    if (quaff(npc, IT_GREENLINGESSENCE, IT_RATLINGEYE) || quaff(npc, IT_RATLINGESSENCE, IT_RATLINGEYE)) {
        return true;
    }
    /* when it is losing, and now and then */
    if (enemy && (npc->a_hp < npc->hp[ST_TOTAL] * 600 || !RANDOM(10)) && npc.try_spell(enemy, SK_BLAST)) {
        return true;
    }
    return fight_spells(npc, enemy);
}

/* every tick: the first step that chooses something to do ends the search (1); otherwise the low driver or the actions
   take over */
int GenericBrain::high(Npc npc) const
{
    if (npc->npc_state.invisible_attack < globals()->ticker) {
        npc->npc_state.invisible_attack = 0; /* the panic is over */
    }
    if (self_destruct(npc) || companion_timeout(npc)) {
        return 1;
    }
    game().riddles.count_down(npc);

    if (heal_self(npc)) {
        return 1;
    }
    dispose_garbage(npc);
    if (spells_on_self(npc)) {
        return 1;
    }
    set_pace(npc);
    return make_light(npc) || protect_master(npc) || help_friend(npc) || fight_magic(npc) || panic_walk(npc) ||
           follow(npc) || look_around(npc);
}

// ----------------------------------------------------------------------
// low(): what it does when it has nothing to do
// ----------------------------------------------------------------------

namespace {

/* the tile, or one beside it the longer it can't get there */
int near_x(int m, int frustration)
{
    return m % MAPX + frust_x(frustration);
}
int near_y(int m, int frustration)
{
    return m / MAPX + frust_y(frustration);
}

/* frustration grows with failed actions, a success resets it */
void count_frustration(Npc npc)
{
    if (npc->last_action == ERR_SUCCESS) {
        npc->npc_state.frustration = 0;
    } else if (npc->last_action == ERR_FAILED) {
        npc->npc_state.frustration++;
    }
}

/* go where someone shouted for help (our help code) */
bool answer_shout(Npc npc)
{
    if (!npc->npc_state.shout_time || npc->npc_state.shout_time + minutes(2) <= globals()->ticker ||
        !npc->npc_state.shout_pos) {
        return false;
    }
    npc->goto_x = near_x(npc->npc_state.shout_pos, globals()->ticker);
    npc->goto_y = near_y(npc->npc_state.shout_pos, globals()->ticker);
    npc->npc_state.job_priority = 2;
    return true;
}

/* go where we last saw an enemy, for 30 seconds */
bool seek_enemy(Npc npc)
{
    if (!npc->npc_state.enemy_pos_time || npc->npc_state.enemy_pos_time + seconds(30) <= globals()->ticker) {
        return false;
    }
    npc->goto_x = near_x(npc->npc_state.enemy_pos, npc->npc_state.frustration);
    npc->goto_y = near_y(npc->npc_state.enemy_pos, npc->npc_state.frustration);
    return true;
}

/* close our doors when nobody stands in or next to them */
bool close_doors(Npc npc)
{
    for (int m : npc->npc.doors_to_close) {
        if (!m) {
            continue;
        }
        const bool in_use = std::ranges::any_of(std::initializer_list<int>{0, 1, -1, MAPX, -MAPX}, [m](int beside) {
            const Tile tile(m + beside);

            return tile->ch || tile->to_ch;
        });
        const Tile where(m);
        const Item door = where.item();

        if (!in_use && door && door->active) {
            set_out(npc, DR_USE, where);
            return true;
        }
    }
    return false;
}

/* keep our lights burning */
bool light_lamps(Npc npc)
{
    for (int m : npc->npc.lights_to_keep) {
        const Tile where(m);
        const Item lamp = m && where.sane() ? where.item() : Item();

        if (lamp && !lamp->active) {
            set_out(npc, DR_USE, where);
            return true;
        }
    }
    return false;
}

/* walk from patrol stop to patrol stop, resting at each */
bool patrol(Npc npc)
{
    if (!npc->npc.patrol_stops[0]) {
        return false;
    }

    int stop = npc->npc_state.next_stop;
    if (stop < 0 || stop >= PATROL_STOPS) {
        npc->npc_state.next_stop = stop = 0;
    }
    if (npc->npc.rest_time > globals()->ticker) {
        return true;
    }

    const int x = near_x(npc->npc.patrol_stops[stop], npc->npc_state.frustration);
    const int y = near_y(npc->npc.patrol_stops[stop], npc->npc_state.frustration);
    const bool gives_up = npc->npc_state.frustration > 20;

    if (!gives_up && abs(npc->x - x) + abs(npc->y - y) >= 4) {
        npc->goto_x = x;
        npc->goto_y = y;
        npc->npc_state.job_priority = 0;
        return true;
    }
    if (!gives_up && npc->npc.patrol_rest) {
        npc->npc.rest_time = globals()->ticker + npc->npc.patrol_rest;
    }
    stop++;
    npc->npc_state.next_stop = stop < PATROL_STOPS && npc->npc.patrol_stops[stop] ? stop : 0;
    npc->npc_state.frustration = 0;
    return true;
}

/* to its place, or to a tile beside it if somebody stands there; false: there is no free one */
bool go_home(Npc npc)
{
    for (int beside : {0, 1, -1, MAPX, -MAPX}) {
        const Tile t(npc->npc.rest_pos + beside);

        if (t.can_enter()) {
            npc->goto_x = t.x();
            npc->goto_y = t.y();
            return true;
        }
    }
    return false;
}

/* walk about at random, maybe not too far from the resting position */
bool random_walk(Npc npc)
{
    if (!npc->npc.random_walk) {
        return false;
    }
    npc->npc_state.job_priority = 0;
    if (npc->npc_state.elapsed >= 1) {
        npc->npc_state.elapsed--;
        return true;
    }
    npc->npc_state.elapsed = npc->npc.random_walk;

    const Tile home(npc->npc.rest_pos);
    for (int tries = 0; tries < 5; tries++) {
        const int x = npc->x - 5 + RANDOM(11);
        const int y = npc->y - 5 + RANDOM(11);

        if (x < 1 || x >= MAPX || y < 1 || y >= MAPY) {
            continue;
        }
        if (npc->npc.random_walk_distance && abs(x - home.x()) + abs(y - home.y()) > npc->npc.random_walk_distance) {
            if (go_home(npc)) {
                return true;
            }
            continue;
        }
        if (Tile::at(x, y).can_enter() && game().visibility.can_go(npc->x, npc->y, x, y)) {
            npc->goto_x = x;
            npc->goto_y = y;
            return true;
        }
    }
    return true;
}

/* go to our resting position and face its direction */
bool go_to_rest(Npc npc)
{
    if (!npc->npc.rest_pos) {
        return false;
    }

    const int x = near_x(npc->npc.rest_pos, npc->npc_state.frustration);
    const int y = near_y(npc->npc.rest_pos, npc->npc_state.frustration);

    npc->npc_state.job_priority = 0;
    if (npc->x != x || npc->y != y) {
        npc->goto_x = x;
        npc->goto_y = y;
        return true;
    }
    if (npc->dir != npc->npc.rest_dir) {
        npc.order_turn(npc->npc.rest_dir);
        return true;
    }
    return false;
}

/* after five minutes, greet everyone again */
void forget_greetings(Npc npc)
{
    if (npc->npc_state.greet_time + minutes(5) >= globals()->ticker) {
        return;
    }
    if (npc->npc_state.talked_to[0]) {
        std::ranges::fill(npc->npc_state.talked_to, 1); /* nobody (0 in the first: it greets nobody at all) */
    }
    npc->npc_state.greet_time = globals()->ticker;
}

/* where the candles stand that Shiva watches over */
constexpr Place SHIVA_CANDLES[] = {{446, 347}, {450, 351}, {457, 348}, {457, 340}, {449, 340}};

/* those of the Black Stronghold who are about */
int stronghold_monsters()
{
    int count = 0;

    for (Character c : Character::all()) {
        if (c->used == USE_ACTIVE && !c.has(CF_BODY | CF_RESPAWN) && c->any.group == GROUP_BLACK_STRONGHOLD) {
            count++;
        }
    }
    return count;
}

/* in the first hours of a day, but not within nine days of the last time, Shiva makes a burnt candle new */
bool relight_candle(Npc npc, Item candle)
{
    const int today = globals()->mdyear * MD_YEAR + globals()->mdday; /* the day alone starts again every year */

    if (globals()->mdtime > 2000 || npc->npc_state.candle_day >= today) {
        return false;
    }
    chlog(npc.nr(), "Created new candle, time=%d, day=%d, last day=%d", globals()->mdtime, today,
          npc->npc_state.candle_day);
    npc->npc_state.candle_day = today + 9;
    candle.switch_to(0);

    fx_add_effect(FX_SPELLVISUAL, 0, candle->x, candle->y, SPELL_VISUAL_CANDLE);
    npc.show_spell_visual(SPELL_VISUAL_PROTECT | SPELL_VISUAL_CASTER); /* silver, the circle and sparks alone */
    npc.speak("Shirak ishagur gorweran dulak!");
    npc->a_mana -= 800 * 1000;
    return true;
}

/* the first so many of Shiva's monsters appear before it, as far as there is room for them */
void summon_monsters(Npc npc, int count)
{
    for (int n = 0; n < count; n++) {
        const Npc monster = Npc::spawn(CT_SHIVA1ST + n, 0);
        if (!monster) {
            npc.speak("create char (%d)", n);
            break;
        }
        if (!monster.place_or_discard(452, 345)) {
            npc.speak("drop char (%d)", n);
            break;
        }
        monster.show_spell_visual(SPELL_VISUAL_GHOST); /* as a new ghost companion */
    }
    npc.show_spell_visual(SPELL_VISUAL_GHOST | SPELL_VISUAL_CASTER);
    npc.speak("Khuzak gurawin duskar!");
    npc->a_mana -= count * 100 * 1000;
    chlog(npc.nr(), "created %d new monsters", count);
}

/* Shiva (NSS_SHIVA, the mage of the Black Stronghold): with mana to spare and few of its monsters about, it relights a
   candle or summons a monster per unlit one */
void shiva_summons(Npc npc)
{
    if (npc->npc.special_sub != NSS_SHIVA || npc->a_mana <= npc->mana[ST_TOTAL] * 900) {
        return;
    }
    if (stronghold_monsters() < 15) {
        int unlit = 0;

        for (const Place p : SHIVA_CANDLES) {
            const Item candle = Tile::at(p.x, p.y).item();

            if (candle && !candle->active) {
                unlit++;
            } else if (candle && relight_candle(npc, candle)) {
                return;
            }
        }
        if (unlit) {
            summon_monsters(npc, unlit);
        }
    }
    npc->a_mana -= 100 * 1000;
}

} // namespace

/* when the NPC has nothing to do: the first step that finds something ends the search */
void GenericBrain::low(Npc npc) const
{
    count_frustration(npc);
    if (loot_graves(npc) || answer_shout(npc) || seek_enemy(npc)) {
        return;
    }
    if (npc->a_hp < npc->hp[ST_TOTAL] * 750) {
        return; /* hurt: it rests */
    }
    if (close_doors(npc) || light_lamps(npc) || patrol(npc) || random_walk(npc) || go_to_rest(npc)) {
        return;
    }
    forget_greetings(npc);
    shiva_summons(npc);
}
