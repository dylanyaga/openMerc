/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* God commands that make and control creatures: #create, #summon, #mirror, #thrall, usurping, Grolm and Gargoyle, #force, #enemy. */

#include <functional>

#include "core/server.h"
#include "game/world/direction.h"
#include "game/characters/character_rules.h"
#include "game/npc/brain_data.h"
#include "net/connection.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"

void god_create(Character cn, int number)
{
    const ItemTemplate x(number);

    if (!x) {
        cn.log(0, "No such item.\n");
        return;
    } else if (!x.sane()) {
        cn.log(0, "Bad item number: %d.\n", number);
        return;
    }
    if (!(x->flags & IF_TAKE)) {
        cn.log(0, "item is not take-able.\n");
        return;
    }
    const Item in = Item::create(number);
    if (!in) {
        cn.log(0, "god_create_item() failed.\n");
        return;
    }
    if (!cn.take(in)) {
        in->used = USE_EMPTY;
        cn.log(0, "Your inventory is full!\n");
        return;
    }
    cn.log(1, "created one %s.\n", in->name);
    chlog(cn.nr(), "IMP: created one %s.", in->name);
    return;
}

/* the next character after this number whose name holds spec1, and spec2 or, when that is a number, whose rank it is */
static int find_next_char(int startcn, char *spec1, char *spec2)
{
    const int rank = isdigit((unsigned char)*spec2) ? atoi(spec2) : -1;

    for (int n = startcn + 1; n < MAXCHARS; n++) {
        const Character c(n);

        if (c.used() && strstr(c->name, spec1) && (rank == -1 ? strstr(c->name, spec2) != nullptr : c.rank() == rank)) {
            return n;
        }
    }
    return 0;
}

/* the looker's own level of being unseen is too low to see him */
static bool invis(Character looker, Character target)
{
    return target.is_invisible() && looker.invis_level() < target.invis_level();
}

/* The character a god names to have done something to: a number, or parts of a name (spec1 and either spec2 or a rank)
   and the which-th of those that `counts` for. None, with the reason told, when there is no such one. */
static Character asked_for(Character cn, const char *verb, char *spec1, char *spec2, int which,
                           const std::function<bool(Character)> &counts)
{
    if (!*spec1) {
        cn.log(0, "%s whom?\n", verb);
        return {};
    }
    if (!*spec2) {
        const Character co(dbatoi(spec1));

        if (!co.sane_used() || !counts(co)) {
            cn.log(0, "No such character.\n");
            return {};
        }
        if (co.is_body()) {
            cn.log(0, "Character recently deceased; try %d.\n", co->corpse.owner);
            return {};
        }
        if (co == cn) {
            cn.log(0, "You can't %s yourself!\n", verb);
            return {};
        }
        return co;
    }
    const bool by_rank = isdigit((unsigned char)*spec2);

    if (by_rank && atoi(spec2) >= RANKS) {
        cn.log(0, "No such rank: %s\n", spec2);
        return {};
    }
    if (!by_rank) {
        titlecase_str(spec2);
    }
    titlecase_str(spec1);

    int found = 0;

    for (int n = 0; (n = find_next_char(n, spec1, spec2)) != 0;) {
        const Character co(n);

        if (!(co == cn) && !co.is_body() && counts(co) && ++found == which) {
            return co;
        }
    }
    const char *second = by_rank ? rank_name[atoi(spec2)] : spec2;

    if (found) {
        cn.log(0, "Only found %d %s %s.\n", found, spec1, second);
    } else {
        cn.log(0, "Couldn't find a %s %s.\n", spec1, second);
    }
    return {};
}

void god_summon(Character cn, char *spec1, char *spec2, char *spec3)
{
    int x, y, xo, yo;
    const bool by_name = *spec2 != 0;
    const Character co = asked_for(cn, "summon", spec1, spec2, *spec3 ? max(atoi(spec3), 1) : 1, [&](Character c) {
        return !invis(cn, c) && !(by_name && c.is_player() && !c.active()); /* nor who sleeps */
    });

    if (!co) {
        return;
    }

    /* in front of the summoner */
    x = cn->x + step_to(cn->dir).dx;
    y = cn->y + step_to(cn->dir).dy;

    xo = co->x;
    yo = co->y;

    if (!co.transfer_to(x, y)) {
        cn.log(0, "god_transfer_char() failed.\n");

        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
        co.show_effect(FX_TELEPORTMIST);

        return;
    }
    cn.log(1, "%s was summoned.\n", co->name);
    chlog(cn.nr(), "IMP: summoned %s.", co->name);
    return;
}

/*   creates a mirror-enemy in front of the target (*spec1) with the skills of target
     with a skillbonus of (*spec2) , no equipment, same spells active              */

void god_mirror(Character cn, char *spec1, char *spec2)
{
    int i, hand, bonus = 0;

    const Character co(dbatoi(spec1));
    if (!*spec1) // no arguments
    {
        cn.log(0, "create mirror-enemy of whom?\n");
        return;
    }
    // the checks hold with or without a bonus (they used to run only without
    // one, so "#mirror nobody 5" copied and changed the empty record 0)
    if (!co.sane_used()) // bad character number
    {
        cn.log(0, "No such character.\n");
        return;
    }
    if (co.is_body()) // dead character
    {
        cn.log(0, "Character recently deceased. \n");
        return;
    }
    if (!co.is_player()) // only mirror players (should we allow usurps?)
    {
        cn.log(0, "%s is not a player, and you can't mirror monsters!\n", co->name);
        return;
    }
    if (co == cn) // self
    {
        cn.log(0, "You want an enemy? Here it is...!\n");
    }
    if (isdigit((unsigned char)*spec2)) {
        bonus = atoi(spec2);
    }

    const Character cc = Character::create(CT_MIRROR_GHOST, 0);

    if (!cc) {
        cn.log(0, "god_create_char() failed.\n");
        return;
    }

    copy_text(cc->name, co->name);
    cc->sprite = co->sprite;
    for (i = 0; i < MAXATTRIB; i++) {
        cc->attrib[i][ST_BARE] = co->attrib[i][ST_BARE];
    }
    cc->hp[ST_BARE] = co->hp[ST_BARE];
    cc->end[ST_BARE] = co->end[ST_BARE];
    cc->mana[ST_BARE] = co->mana[ST_BARE];
    for (i = SK_HAND + 1; i < MAXSKILL; i++) {
        cc->skill[i][ST_BARE] = co->skill[i][ST_BARE];
    }

    // the mirror fights bare-handed: its hand to hand becomes the target's
    // weapon skill plus the bonus, and it gets the god's weapon and armour
    // values (as bonuses: the recompute rebuilds weapon/armor from them).
    // These used to be written to the target player, whose hand to hand
    // skill was replaced for good, and the mirror got neither.
    hand = cc->skill[SK_HAND][ST_BARE];
    if (co->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_SEYAN_DU)) // TH -> hand2hand (str,str,agi)
    {
        hand = co->skill[SK_TWOHAND][ST_BARE] + bonus +
               (co->attrib[AT_STREN][ST_BARE] - co->attrib[AT_BRAVE][ST_BARE]) / 5;
    } else if (co->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) // Dag-> hand2hand (wil,agi,int)
    {
        hand = co->skill[SK_DAGGER][ST_BARE] + bonus +
               (co->attrib[AT_INT][ST_BARE] - co->attrib[AT_STREN][ST_BARE]) / 5;
    } else if (co->kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR)) // Swo-> hand2hand (wil,agi,str)
    {
        hand = co->skill[SK_SWORD][ST_BARE] + bonus;
    }
    cc->skill[SK_HAND][ST_BARE] = max(0, min(hand, 250));

    cc->weapon_bonus = min((int)cn->weapon, 250);
    cc->armor_bonus = min((int)cn->armor, 250);
    cc.update();

    if (!cc.place_or_discard(cn->x, cn->y)) {
        cn.log(0, "There is no room for a mirror.\n");
        return;
    }

    if (Npc mirror = cc.as_npc()) { /* a new character from a template: an NPC */
        mirror.make_enemy(co, 1);
    }
    cn.log(0, "Mirror of %s active (bonus: %s) \n", spec1, spec2);
    chlog(cn.nr(), "IMP: created mirror against %s.", co->name);
    return;
}

int god_thrall(Character cn, char *spec1, char *spec2)
{
    int x, y;
    const Character co = asked_for(cn, "enthrall", spec1, spec2, 1, [](Character) { return true; });

    if (!co) {
        return 0;
    }
    if (co.is_player()) {
        cn.log(0, "%s is a player, and you can't enthrall players!\n", co->name);
        return 0;
    }

    if (co.is_companion()) {
        cn.log(0, "%s is a companion/thrall, and you can't enthrall them!\n", co->name);
        return 0;
    }

    /* in front of the summoner */
    x = cn->x + step_to(cn->dir).dx;
    y = cn->y + step_to(cn->dir).dy;

    const Character ct = Character::create(co->temp, 1);

    if (!ct) {
        cn.log(0, "god_create_char() failed.\n");
        return 0;
    }

    copy_text(ct->name, co->name);
    copy_text(ct->reference, co->reference);
    copy_text(ct->description, co->description);

    /* tricky: make thrall act like a ghost companion */
    ct->temp = CT_COMPANION;
    ct->npc.die_at = globals()->ticker + hours(168); // die in one week if not otherwise
    ct->any.group = cn.own_group();
    ct->npc.help_group = cn.own_group(); // protect all other members of this group

    /* make thrall harmless */
    ct->npc.fight_mode = 0;         // do not interfere in fights
    ct->npc_state.frustration = 0;  // no walking around
    ct->npc.attack_groups[0] = 0;   // don't attack anyone
    ct->npc_state.enemies[0] = 0;   // no enemies
    ct->npc_state.master = cn.nr(); // obey and protect enthraller

    ct->flags |= CF_SHUTUP | CF_THRALL;

    for (auto [slot, it] : ct.worn()) {
        if (it->flags & IF_LABYDESTROY) {
            it->used = 0;
            ct->worn[slot] = 0;
        }
    }

    for (auto [slot, it] : ct.inventory()) {
        if (it->flags & IF_LABYDESTROY) {
            it->used = 0;
            ct->item[slot] = 0;
        }
    }

    if (const Item in = ct.hand().item(); in && (in->flags & IF_LABYDESTROY)) {
        in->used = 0;
        ct.hand().clear();
    }

    if (!ct.place_near(x, y)) {
        cn.log(0, "god_drop_char_fuzzy() called from god_thrall() failed.\n");
        ct.discard();
        return 0;
    }
    cn.log(1, "%s was enthralled.\n", co->name);
    chlog(cn.nr(), "IMP: enthralled %s.", co->name);
    return ct.nr();
}

void god_usurp(Character cn, Character co)
{
    int nr;

    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used() || !(co.sane() && !co.is_player())) {
        cn.log(0, "Character %d is not an NPC.\n", co.nr());
        return;
    }

    chlog(cn.nr(), "IMP: Usurping %s (%d, t=%d)", co->name, co.nr(), co->temp);

    co->flags |= CF_USURP;
    nr = cn->connection;

    co->connection = nr;
    game().net.connection(nr).usnr = co.nr();

    if (cn.is_usurp()) {
        co->any.usurped_by = cn->any.usurped_by;
        cn->any.usurped_by = 0;
    } else {
        co->any.usurped_by = cn.nr();
        cn->flags |= CF_CCP;
    }

    if (cn.is_player()) {
        cn->tavern_x = cn->x;
        cn->tavern_y = cn->y;
        cn.transfer_to(10, 10);
        if (!cn->player.afk) {
            cn.toggle_afk(NULL);
        }
    }
    game().login.log_out(cn, nr, LO_USURP);

    co.update();
}

void god_exit_usurp(Character cn)
{
    int nr;

    cn->flags &= ~(CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
    const Character co(cn->any.usurped_by);
    co->flags &= ~CF_CCP;

    nr = cn->connection;

    co->connection = nr;
    game().net.connection(nr).usnr = co.nr();
    co.transfer_to(TEMPLE_OF_SKUA.x, TEMPLE_OF_SKUA.y); // simulate recall
    co.toggle_afk(NULL);

    cn.update();
}

void god_grolm(Character cn)
{
    const Character co = Npc::spawn(CT_GROLM, 1);
    if (co) {
        chlog(cn.nr(), "IMP: is now playing %s (%d)", co->name, co.nr());
        god_usurp(cn, co);
    }
}

/* Grolmy's number; 0, and cn is told, when he is dead */
static int grolmy(Character cn)
{
    for (Character c : Character::all()) {
        if (c->temp == CT_GROLMY && c->used == USE_ACTIVE && !c.is_body()) {
            return c.nr();
        }
    }
    cn.log(1, "Grolmy is dead.\n");
    return 0;
}

void god_grolm_info(Character cn)
{
    static const char *states[3] = {"at_home", "moving_out", "moving_in"};
    const Character co(grolmy(cn));

    if (!co) {
        return;
    }

    cn.log(2, "Current state=%s, runs=%d, timer=%2.2fm, id=%d.\n",
           (StunrunData(co).state() >= 0 && StunrunData(co).state() <= 2) ? states[StunrunData(co).state()] : "unknown",
           StunrunData(co).runs(), (double)(globals()->ticker - StunrunData(co).hometime()) / (TICKS * 60.0), co.nr());
}

void god_grolm_start(Character cn)
{
    const Character co(grolmy(cn));

    if (!co) {
        return;
    }

    if (StunrunData(co).state() != 0) {
        cn.log(1, "Grolmy is already moving.\n");
        return;
    }

    StunrunData(co).set_state(1);
}

void god_gargoyle(Character cn)
{
    const Character co = Npc::spawn(CT_GARGOYLE, 1);
    if (co) {
        chlog(cn.nr(), "is now playing %s (%d)", co->name, co.nr());
        god_usurp(cn, co);
    }
}

void god_minor_racechange(Character cn,
                          int t) // note: cannot deal with values which are already higher than the new max!
{
    const CharTemplate race(t);
    int n;

    if (!cn.sane() || !race.sane()) {
        return;
    }

    chlog(cn.nr(), "Changed into %s", race->name);

    cn->hp[ST_PRESET] = race->hp[ST_PRESET];
    cn->hp[ST_MAX] = race->hp[ST_MAX];
    cn->hp[ST_DIFFICULTY] = race->hp[ST_DIFFICULTY];

    cn->end[ST_PRESET] = race->end[ST_PRESET];
    cn->end[ST_MAX] = race->end[ST_MAX];
    cn->end[ST_DIFFICULTY] = race->end[ST_DIFFICULTY];

    cn->mana[ST_PRESET] = race->mana[ST_PRESET];
    cn->mana[ST_MAX] = race->mana[ST_MAX];
    cn->mana[ST_DIFFICULTY] = race->mana[ST_DIFFICULTY];

    cn->sprite = race->sprite;

    if (cn->kindred & KIN_PURPLE) {
        cn->kindred = race->kindred | KIN_PURPLE;
    } else {
        cn->kindred = race->kindred;
    }

    cn->temp = t;
    cn->weapon_bonus = race->weapon_bonus;
    cn->armor_bonus = race->armor_bonus;
    cn->gethit_bonus = race->gethit_bonus;

    // character flags??

    for (n = 0; n < MAXATTRIB; n++) {
        cn->attrib[n][ST_PRESET] = race->attrib[n][ST_PRESET];
        cn->attrib[n][ST_MAX] = race->attrib[n][ST_MAX];
        cn->attrib[n][ST_DIFFICULTY] = race->attrib[n][ST_DIFFICULTY];
    }

    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][ST_BARE] == 0 && race->skill[n][ST_BARE]) {
            cn->skill[n][ST_BARE] = race->skill[n][ST_BARE];
            xlog("added %s to %s", skill_table[n].name, cn->name);
        }
        cn->skill[n][ST_PRESET] = race->skill[n][ST_PRESET];
        cn->skill[n][ST_MAX] = race->skill[n][ST_MAX];
        cn->skill[n][ST_DIFFICULTY] = race->skill[n][ST_DIFFICULTY];
    }

    cn->player.rank_bonus = 0; // reset level
    cn.check_new_level();
}

void god_force(Character cn, char *whom, char *text)
{
    if (cn.nr() <= 0) {
        return;
    }

    if (!*whom) {
        cn.log(0, "#FORCE whom?\n");
        return;
    }
    const Character co(cn.char_from_arg(whom));
    if (co.nr() <= 0) {
        cn.log(0, "No such character.\n");
        return;
    }
    if (!co.used()) {
        cn.log(0, "Character is not active.\n");
        return;
    }
    if (co.is_player() && !cn.is_god()) {
        cn.log(0, "Not allowed to #FORCE players.\n");
        return;
    }
    if (!text || !*text) {
        cn.log(0, "#FORCE %s to what?\n", co->name);
        return;
    }
    chlog(cn.nr(), "IMP: Forced %s (%d) to \"%s\"", co->name, co.nr(), text);
    co.say(text);
    cn.log(2, "%s was forced.\n", co->name);
}

/* CS, 991205: #ENEMY <NPC> <char> */
void do_enemy(Character cn, char *npc, char *victim)
{
    if (!*npc) {
        cn.log(0, "Make whom the enemy of whom?\n");
        return;
    }
    const Character co(dbatoi(npc));
    if (!co) {
        cn.log(0, "No such character: '%s'.\n", npc);
        return;
    }
    if (!co.used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (co.is_player()) {
        cn.log(0, "#ENEMY only works on NPCs; %s is a player.\n", co->name);
        return;
    }
    Npc enemy_of = co.as_npc();
    if (!enemy_of) {
        cn.log(0, "#ENEMY only works on NPCs; %s is dead.\n", co->name);
        return;
    }
    if (!*victim) {
        enemy_of.tell_enemies(cn);
        return;
    }
    const Character cv(dbatoi(victim));
    if (!cv) {
        cn.log(0, "No such character: '%s'.\n", victim);
        return;
    }
    if (!cv.used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (enemy_of.has_enemy(cv)) {
        if (!enemy_of.remove_enemy(cv.nr())) {
            cn.log(0, "Can't remove %s from %s's enemy list!\n", cv->name, co->name);
            xlog("#ENEMY failed to remove %s from %s's enemy list.", cv->name, co->name);
        } else {
            cn.log(0, "Removed %s from %s's enemy list.\n", cv->name, co->name);
            chlog(cn.nr(), "IMP: Removed %s from %s's enemy list.\n", cv->name, co->name);
        }
        return;
    }
    if (co->any.group == cv->any.group) {
        cn.log(0, "%s refuses to fight %s.\n", co->name, cv->name);
        return;
    }
    if (!enemy_of.make_enemy(cv, 1)) {
        cn.log(0, "%s can't handle any more enemies.\n", co->name);
        return;
    }
    if (co->npc.say_enemy[0]) {
        co.speak_line(co->npc.say_enemy, cv->name);
    }
    chlog(cn.nr(), "IMP: Made %s an enemy of %s", cv->name, co->name);
    chlog(co.nr(), "Added %s to kill list (#ENEMY by %s)", cv->name, cn->name);
    cn.log(2, "%s is now an enemy of %s.\n", cv->name, co->name);
}
