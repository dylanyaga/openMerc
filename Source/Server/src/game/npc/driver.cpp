/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include <algorithm>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/spell_steps.h"
#include "game/skills/spell.h"
#include "game/npc/frust.h"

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
   63:     obey and protect character X (master)
   64:     self destruct in X ticks (companion??)
   65:     friend is under attack - help by magic etc.
   66:     gives item X in exchange for item from 49
   67:     timeout for greeting
   68:     value of knowledge (attack_time??)
   69:     follow character X (attack_victim??)
   70:     last time we called our god for help
   71:     talkativity (talkative)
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

int Character::distance_to(Character co) const
{
    Character cn = *this;
    return max(abs(cn->x - co->x), abs(cn->y - co->y));
}

int Npc::make_enemy(Character co, int always) const
{
    Character cn = *this;
    int n, idx, d1, d2, cc;

    // don't attack anyone of the same group. Never, never, never.
    if (cn->any.group == co->any.group) {
        return 0;
    }
    // Group 1 mobs shall not attack ghost companions.
    // Ishtar said 65536 to 65536+4096, I hope this is OK.
    if (!always && (cn->any.group == 1) && (co->any.group & 0x10000)) {
        return 0;
    }

    if (!always && (cn->points_tot + 500) * 25 < co->points_tot) {
        return 0;
    }

    cn->npc_state.enemy_pos = XY2M(co->x, co->y);
    cn->npc_state.enemy_pos_time = globals()->ticker;

    cc = cn->attack_cn;

    d1 = Character(cn).distance_to(Character(cc));
    d2 = Character(cn).distance_to(Character(co));

    if (!cn->attack_cn || (d1 > d2 && (globals()->flags & GF_CLOSEENEMY)) ||
        (d1 == d2 && (!cc || Character(cc)->attack_cn != cn.nr()) && co->attack_cn == cn.nr())) {
        cn->attack_cn = co.nr();
        cn->goto_x = 0; // cancel goto (patrol) as well
        cn->npc_state.job_priority = 2;
    }

    idx = co.nr() | (co.identity() << 16);

    for (n = 0; n < ENEMIES; n++) {
        if (cn->npc_state.enemies[n] == idx) {
            return 0;
        }
    }

    for (n = ENEMIES - 1; n > 0; n--) {
        cn->npc_state.enemies[n] = cn->npc_state.enemies[n - 1];
    }

    cn->npc_state.enemies[0] = idx;

    return 1;
}

int Npc::has_enemy(Character co) const
{
    Character cn = *this;
    int n, idx;

    idx = co.nr() | (co.identity() << 16);

    for (n = 0; n < ENEMIES; n++) {
        if (cn->npc_state.enemies[n] == idx) {
            return 1;
        }
    }

    return 0;
}

int Npc::tell_enemies(Character cn) const
{
    Character npc = *this;
    int none = 1;
    int n;
    int cv;

    cn.log(2, "Enemies of %s:\n", npc->name);
    for (n = 0; n < ENEMIES; n++) {
        if ((cv = npc->npc_state.enemies[n] & 0xFFFF)) {
            cn.log(2, "  %s\n", Character(cv)->name);
            none = 0;
        }
    }
    if (none) {
        cn.log(2, "-none-\n");
        return 0;
    }
    return 1;
}

int Npc::remove_enemy(int enemy) const
{
    Character npc = *this;
    int found = 0;
    int n;

    for (n = 0; n < ENEMIES; n++) {
        if ((npc->npc_state.enemies[n] & 0xFFFF) == enemy) {
            found = 1;
        }
        if (found) {
            if (n < ENEMIES - 1) {
                npc->npc_state.enemies[n] = npc->npc_state.enemies[n + 1];
            } else {
                npc->npc_state.enemies[n] = 0;
            }
        }
    }
    return found;
}

/* say one of the NPC's canned response messages, with optional name. */
void Npc::say_text(int n, char *name) const
{
    Character npc = *this;
    if (npc.has(CF_SHUTUP)) {
        return;
    }

    const char *text = nullptr;
    switch (n) {
    case SAY_KILL:
        text = npc->npc.say_kill;
        break;
    case SAY_ENEMY:
        text = npc->npc.say_enemy;
        break;
    case SAY_GREETING:
        text = npc->npc.say_greeting;
        break;
    case SAY_DEATH:
        text = npc->npc.say_death;
        break;
    case SAY_GUARD_SHOUT:
        text = npc->npc.say_guard_shout;
        break;
    case SAY_RESCUE:
        text = npc->npc.say_rescue;
        break;
    case SAY_WARNING:
        text = npc->npc.say_warning;
        break;
    default:
        return;
    }
    if (text[0]) {
        if (npc->temp == CT_COMPANION) {
            if (npc->npc.talkative == -10) {
                npc.speak(text, name);
            }
        } else {
            npc.speak(text, name);
        }
    }
}

// ***************************************
// *         Message Handlers            *
// ***************************************

int is_potion(int in)
{
    static int potions[] = {101, 102, 127, 131, 135, 148, 224, 273, 274, 449};
    int tn, n;

    tn = Item(in)->temp;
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

    tn = Item(in)->temp;
    return ((tn >= 699) && (tn <= 716)) || ((tn >= 175) && (tn <= 178)) || ((tn >= 181) && (tn <= 189));
}

const std::vector<int> &unique_templates(void)
{
    static const std::vector<int> unique = {280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 525, 526,
                                            527, 528, 529, 530, 531, 532, 533, 534, 535, 536, 537, 538, 539, 540, 541,
                                            542, 543, 544, 545, 546, 547, 548, 549, 550, 551, 552, 553, 554, 555, 556,
                                            572, 573, 574, 575, 576, 577, 578, 579, 580, 581, 582, 583, 584, 585, 586};

    return unique;
}

int is_unique(int in)
{
    const auto &unique = unique_templates();

    return std::find(unique.begin(), unique.end(), (int)Item(in)->temp) != unique.end();
}

int Character::count_uniques() const
{
    Character cn = *this;
    int n, in, cnt = 0;

    if (cn.is_building()) {
        cn.log(0, "Not in build mode.\n");
        return 0;
    }

    if ((in = cn.hand().item().nr()) && is_unique(in)) {
        cnt++;
    }
    for (auto [slot, it] : cn.inventory()) {
        if (is_unique(it.nr())) {
            cnt++;
        }
    }
    for (auto [slot, it] : cn.worn()) {
        if (is_unique(it.nr())) {
            cnt++;
        }
    }
    for (n = 0; n < MAXDEPOT; n++) {
        if ((in = cn->depot[n]) && is_unique(in)) {
            cnt++;
        }
    }
    return cnt;
}

// ********************************
// *       High Prio Driver       *
// ********************************

int Character::spell_cost(int spell) const
{
    const Spell *s = ::spell(spell);
    return s ? s->npc_cost(*this) : 9999;
}

int Npc::try_spell(Character co, int spell) const
{
    Character cn = *this;
    int mana, n, in, tmp;

    if (cn.has(CF_NOMAGIC)) {
        return 0;
    }
    if (co->used != USE_ACTIVE) {
        return 0;
    }
    if (co.is_body()) {
        return 0;
    }

    if (!cn->skill[spell][ST_BARE]) // we don't know this spell
    {
        return 0;
    }

    if (co.has(CF_STONED)) {
        return 0; // he's stoned, dont spell him
    }
    // dont blast if enemies armor is too strong
    if (spell == SK_BLAST && cn->skill[SK_BLAST][ST_TOTAL] - co->armor < 10) {
        return 0;
    }

    // dont curse if chances of success are bad
    if (spell == SK_CURSE && 10 * cn->skill[SK_CURSE][ST_TOTAL] / max(1, co->skill[SK_RESIST][ST_TOTAL]) < 7) {
        return 0;
    }

    // dont stun if chances of success are bad
    if (spell == SK_STUN && 10 * cn->skill[SK_STUN][ST_TOTAL] / max(1, co->skill[SK_RESIST][ST_TOTAL]) < 5) {
        return 0;
    }

    if (cn.has_spell(SK_BLAST)) { /* still exhausted */
        return 0;
    }

    mana = cn->a_mana / 1000;

    for (n = 0; n < MAXSPELL; n++) {
        if ((in = co->spell[n]) != 0) {
            if (Item(in)->temp == spell &&
                Item(in)->power + 10 >=
                        (unsigned int)spell_immunity(cn->skill[spell][ST_TOTAL], co->skill[SK_IMMUN][ST_TOTAL]) &&
                Item(in)->active > Item(in)->duration / 2) {
                break;
            }
        }
    }

    if (n == MAXSPELL) {
        const Spell *s = ::spell(spell);
        tmp = s ? s->queue_flag() : 0;
        if (mana >= Character(cn).spell_cost(spell) && !(co->any.queued_spells & tmp)) {
            cn->skill_nr = spell;
            cn->skill_target1 = co.nr();
            co->any.queued_spells |= tmp;
            fx_add_effect(FX_UNQUEUESPELL, 8, co.nr(), tmp, 0);
            return 1;
        }
    }

    return 0;
}

void Npc::die_as_companion() const
{
    Character cn = *this;
    cn.show_effect(FX_CASTERMAGIC);
    cn.show_spell_visual(SPELL_VISUAL_GHOST_LEAVE);
    cn.destroy_items();
    cn->gold = 0;
    cn.die(Character());
}

// ********************************
// *        Low Prio Driver       *
// ********************************

// grave looting and friends

void Npc::restock_shop() const
{
    Character cn = *this;
    int n, m, x, z, in, temp;
    int sale[10];

    for (n = 0; n < SALE; n++) {
        sale[n] = cn->npc.sale[n];
    }

    // check if we have free space (at least 10)
    cn.sort_inventory("v");
    for (n = m = x = 0; n < MAXINV; n++) {
        if (!(in = cn->item[n])) {
            m++;
        } else {
            for (z = 0; z < 10; z++) {
                if (Item(in)->temp == sale[z]) {
                    sale[z] = 0;
                    break;
                }
            }
            if (z == 10) {
                x = n;
            }
        }
    }
    if (m < 2 && cn->item[x]) {
        in = cn->item[x];

        if (RANDOM(2) && (Item(in)->flags & IF_DONATE)) {
            god_donate_item(in, 0);
        } else {
            Item(in)->used = USE_EMPTY;
        }
        cn->item[x] = 0;
    }

    // check if our store is complete
    for (n = 0; n < 10; n++) {
        temp = sale[n];
        if (!temp) {
            continue;
        }
        in = Item::create(temp).nr();
        if (in) {
            if (!cn.take(Item(in))) {
                Item(in)->used = USE_EMPTY;
            }
        }
    }

    // small-repair all items (set current max_damage and age to zero)
    // junk all items needing serious repair
    for (auto [slot, it] : cn.inventory()) {
        if (it->damage_state || (it->flags & IF_SHOPDESTROY)) {
            it->used = USE_EMPTY;
            cn->item[slot] = 0;
        } else {
            it->current_damage = 0;
            it->current_age[0] = 0;
            it->current_age[1] = 0;
        }
    }
    cn.sort_inventory("v");
}
