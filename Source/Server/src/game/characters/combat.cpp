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
 * Combat: attacking, hurting and dying, the experience it earns, new ranks,
 * who may attack whom, enemies and fleeing. Character methods, declared in
 * core/entity/character.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/characters/character_rules.h"
#include "game/npc/driver.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

int Character::score() const
{
    Character cn = *this;
    return (int)(sqrt(cn->points_tot)) / 7 + 7;
}

void Character::forget_as_enemy() const
{
    Character co = *this;
    int n, m;

    for (n = 1; n < MAXCHARS; n++) {
        for (m = 0; m < 4; m++) {
            if (Character(n)->enemy[m] == co.nr()) {
                Character(n)->enemy[m] = 0;
            }
        }
    }
}

// For examining a corpse for special stuff at a glance with Sense Magic.
// msg must be a Character::log() format string like "you see %s in the corpse.\n".
void Character::sense_corpse(Character co, const char *msg) const
{
    Character cn = *this;
    int in;

    // Check for unique weapon in hand
    if ((in = co->worn[WN_RHAND]) && is_unique(in) && cn->skill[SK_SENSE][ST_TOTAL] > RANDOM(200)) {
        cn.log(0, msg, "a rare weapon");
    }
    // Check for items in inventory
    /* SH 30.06.00 */
    for (auto [slot, it] : co.inventory()) {
        if (!(it->flags & IF_MAGIC)) {
            continue; // this item havent 'magic' flag
        }
        if (is_unique(it.nr()) && cn->skill[SK_SENSE][ST_TOTAL] > RANDOM(200)) {
            cn.log(0, msg, "a rare weapon");
            continue;
        }
        if (is_scroll(it.nr()) && cn->skill[SK_SENSE][ST_TOTAL] > RANDOM(200)) {
            cn.log(0, msg, "a magical scroll");
            continue;
        }
        if (is_potion(it.nr()) && cn->skill[SK_SENSE][ST_TOTAL] > RANDOM(200)) {
            cn.log(0, msg, "a magical potion");
            continue;
        }
        if ((it->placement & 0x00) && cn->skill[SK_SENSE][ST_TOTAL] > RANDOM(200)) {
            cn.log(0, msg, " a magical belt");
            continue;
        }
    }
}

// note: cn may be zero!!
/* the sound a dying character makes: Grolms and Gargoyles (by what they
   look like: sprite sets 10 and 16) have their own cries, 17 and 18; the
   rest use their sound group's death cry (sound + 2). The original gave the
   species cries only to the pentagram/arena Grolms and Gargoyles (templates
   364-381); a data fix can't do it, as `sound` is the base of a whole
   group (spell +1, death +2, miss +3, hit +4, ...). */
int Character::death_cry() const
{
    Character co = *this;
    int sprite = co->sprite;

    if (sprite >= 2000) {
        switch ((sprite - 2000) / 1024) {
        case 10:
            return 17; // Grolm
        case 16:
            return 18; // Gargoyle
        }
    }
    return co.sound_of(SND_DEATH);
}

int Character::killed_class(int val) const
{
    Character cn = *this;
    int bit, tmp;

    if (val < 32) {
        bit = 1 << (val);
        tmp = cn->player.kill_flags[0] & bit;
        cn->player.kill_flags[0] |= bit;
        return tmp;
    } else if (val < 64) {
        bit = 1 << (val - 32);
        tmp = cn->player.kill_flags[1] & bit;
        cn->player.kill_flags[1] |= bit;
        return tmp;
    } else if (val < 96) {
        bit = 1 << (val - 64);
        tmp = cn->player.kill_flags[2] & bit;
        cn->player.kill_flags[2] |= bit;
        return tmp;
    } else {
        bit = 1 << (val - 96);
        tmp = cn->player.kill_flags[3] & bit;
        cn->player.kill_flags[3] |= bit;
        return tmp;
    }
}

/* a god's slap: -5000 hit points, endurance and mana (each only above
   10000), told to the target, the bystanders and the god (by; none for
   the punishment of a faked "Name: \"" line) */
void Character::slap(Character by) const
{
    Character co = *this;
    Character cn = by;

    if (co->a_hp > 10000) {
        co->a_hp -= 5000;
    }
    if (co->a_end > 10000) {
        co->a_end -= 5000;
    }
    if (co->a_mana > 10000) {
        co->a_mana -= 5000;
    }

    if (cn) {
        cn.log(1, "Slapped %s.\n", co->reference);
    }
    co.log(0, "A god reaches down and slaps you in the face.\n");
    game().map.area_log(cn, co, co->x, co->y, 1, "A god reaches down and slaps %s in the face.\n", co->reference);
    chlog(cn.nr(), "IMP: slapped %s (%d)", co->name, co.nr());
}

void Character::die(Character cn) const
{
    Character co = *this;
    int n, in, wimp, cc, fn;
    unsigned long long mf;

    co.notice_died(cn);

    if (cn) {
        chlog(cn.nr(), "Killed %s (%d)", co->name, co.nr());
    } else {
        chlog(co.nr(), "Died");
    }

    mf = Tile::at(co->x, co->y)->flags;
    if (cn) {
        mf &= Tile::at(cn->x, cn->y)->flags;
    }

    {
        int cry = co.death_cry();
        game().map.area_sound(co, Character(), co->x, co->y, cry);
        co.hear_sound(cry);
    }

    // cleanup for ghost companions: by template, not by rules (a god playing one changes who drives it, not what it was made as)
    if (co->temp == CT_COMPANION) {
        cc = co->npc_state.master;
        if (Character(cc).sane() && (Character(cc)->player.companion == co.nr())) {
            Character(cc)->player.companion = 0;
        }
        co->npc_state.master = 0;
    }

    // a player (or a follower of one) killed someone or something
    if (cn && cn != co) {
        cn.rules().death.credit_kill(cn, co, mf);
    }

    co.rules().death.note_death(co, cn);
    co.forget_as_enemy();

    // really kill co:

    // check for Guardian Angel
    for (n = wimp = 0; n < MAXSPELL; n++) {
        if ((in = co->spell[n]) != 0) {
            chlog(co.nr(), "spell active: %s, power of %d", Item(in)->name, Item(in)->power);
            if (Item(in)->temp == SK_WIMPY) {
                wimp = Item(in)->power / 2;
            }
        }
    }

    if (mf & MF_ARENA) {
        wimp = 205;
    }

    // drop all items and money in original place (hehehe...), leave a body
    Character body = co.rules().death.leave_body(co, cn, wimp, mf);
    if (!body) {
        return;
    }
    // show death and tomb animations and schedule respawn
    fn = fx_add_effect(FX_DEATHMIST, 0, body->x, body->y, body.nr());
    Effect(fn)->data[FXD_KILLER] = cn.nr();
}

bool Character::can_flee() const
{
    Character cn = *this;
    int per = 0, co, ste, m, chance;

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0 && Character(co)->current_enemy != cn.nr()) {
            cn->enemy[m] = 0;
        }
    }

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0 && Character(co)->attack_cn != cn.nr()) {
            cn->enemy[m] = 0;
        }
    }

    if (!cn->enemy[0] && !cn->enemy[1] && !cn->enemy[2] && !cn->enemy[3]) {
        return 1;
    }

    if (cn->escape_timer) {
        return 0;
    }

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0) {
            per += Character(co)->skill[SK_PERCEPT][ST_TOTAL];
        }
    }

    ste = cn->skill[SK_STEALTH][ST_TOTAL];

    chance = ste * 15 / per;
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 18) {
        chance = 18;
    }

    if (RANDOM(20) <= chance) {
        cn.log(1, "You manage to escape!\n");
        for (m = 0; m < 4; m++) {
            cn->enemy[m] = 0;
        }
        cn.forget_as_enemy();
        return 1;
    }

    cn->escape_timer = TICKS;
    cn.log(0, "You cannot escape!\n");

    return 0;
}

static void add_enemy(Character cn, Character co)
{
    if (cn->enemy[0] != co.nr() && cn->enemy[1] != co.nr() && cn->enemy[2] != co.nr() && cn->enemy[3] != co.nr()) {
        if (!cn->enemy[0]) {
            cn->enemy[0] = co.nr();
        } else if (!cn->enemy[1]) {
            cn->enemy[1] = co.nr();
        } else if (!cn->enemy[2]) {
            cn->enemy[2] = co.nr();
        } else if (!cn->enemy[3]) {
            cn->enemy[3] = co.nr();
        }
    }
}

int Character::fight_skill() const
{
    Character cn = *this;
    int in;

    in = cn->worn[WN_RHAND];
    if (!in) {
        return max(cn->skill[SK_KARATE][ST_TOTAL], cn->skill[SK_HAND][ST_TOTAL]);
    }

    if (Item(in)->flags & IF_WP_SWORD) {
        return cn->skill[SK_SWORD][ST_TOTAL];
    }
    if (Item(in)->flags & IF_WP_DAGGER) {
        return cn->skill[SK_DAGGER][ST_TOTAL];
    }
    if (Item(in)->flags & IF_WP_AXE) {
        return cn->skill[SK_AXE][ST_TOTAL];
    }
    if (Item(in)->flags & IF_WP_STAFF) {
        return cn->skill[SK_STAFF][ST_TOTAL];
    }
    if (Item(in)->flags & IF_WP_TWOHAND) {
        return cn->skill[SK_TWOHAND][ST_TOTAL];
    }

    return max(cn->skill[SK_KARATE][ST_TOTAL], cn->skill[SK_HAND][ST_TOTAL]);
}

void Character::give_exp(int p, int gflag, int rank) const
{
    Character cn = *this;
    int n, c, co, s, master;

    if (p < 0) {
        xlog("PANIC: do_give_exp got negative amount");
        return;
    }

    if (gflag) {
        if (cn.is_player()) {
            for (n = 0, c = 1; n < GROUP_MEMBERS; n++) {
                if ((co = cn->player.group_members[n]) != 0 && Character(co).has_in_group(cn) &&
                    cn.sees(Character(co))) {
                    c++;
                }
            }

            for (n = 0, s = 0; n < GROUP_MEMBERS; n++) {
                if ((co = cn->player.group_members[n]) != 0 && Character(co).has_in_group(cn) &&
                    cn.sees(Character(co))) {
                    Character(co).give_exp(p / c, 0, rank);
                    s += p / c;
                }
            }
            cn.give_exp(p - s, 0, rank);
        } else // we're an NPC
        {
            if ((co = cn->npc_state.master) != 0) // we are the follower of someone
            {
                cn.give_exp(p, 0, rank);
                if ((master = cn->npc_state.master) > 0 && master < MAXCHARS &&
                    Character(master)->points_tot > cn->points_tot) {
                    cn->npc_state.exp_earned += Character(master).scale_exp(rank, p);
                } else {
                    cn->npc_state.exp_earned += cn.scale_exp(rank, p);
                }
            }
        }
    } else {
        if (rank >= 0 && rank <= 24) {
            if ((master = cn->npc_state.master) > 0 && master < MAXCHARS &&
                Character(master)->points_tot > cn->points_tot) {
                p = Character(master).scale_exp(rank, p);
            } else {
                p = cn.scale_exp(rank, p);
            }
        }
        if (p) {
            cn->points += p;
            cn->points_tot += p;
            cn.log(1, "You get %d experience points.\n", p);

            cn.log(1, "Experience until next rank: %d\n", Ranks::to_next(cn->points_tot));
            cn.notice_got_exp(p);
            chlog(cn.nr(), "Gets %d EXP", p);
            cn.update();
            cn.check_new_level();
        }
    }
}

// right now we know only four types: 0=normal, 1=blast, 2=holy water/staff of kill undead, 3=gethit
// returns actual damage done
int Character::hurt(Character cn, int dam, int type) const
{
    Character co = *this;
    int tmp = 0, rank = 0, noexp = 0;
    unsigned long long mf;

    mf = Tile::at(co->x, co->y)->flags;
    if (cn) {
        mf |= Tile::at(cn->x, cn->y)->flags;
    }

    if (co.is_body()) {
        return 0;
    }

    if (co.rules().fight.armor_wears) {
        co.damage_armor(dam);
    }

    // no exp for hurting one's master
    if (cn.rules().fight.serves(cn, co)) {
        noexp = 1;
    }

    // no exp for killing players
    if (!co.rules().fight.gives_exp_when_hit) {
        noexp = 1;
    }

    // no exp for killing ghosts: by template, as above
    if (co->temp == CT_COMPANION && !co.has(CF_THRALL)) {
        noexp = 1;
    }

    for (auto [slot, it] : co.spells()) {
        if (it->temp == SK_MSHIELD) {
            tmp = it->active / 1024 + 1;

            tmp = (dam + tmp - co->armor) * 5;

            if (tmp > 0) {
                if ((unsigned int)tmp >= it->active) {
                    co->spell[slot] = 0;
                    it->used = 0;
                    co.update();
                } else {
                    it->active -= tmp;
                    it->armor[1] = it->active / 1024 + 1;
                    it->power = it->active / 256;
                    co.update();
                }
            }
        }
    }

    if (type == 0) {
        dam -= co->armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 250;
        }
    } else if (type == 3) {
        dam *= 1000;
    } else {
        dam -= co->armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 750;
        }
    }

    if (co.has(CF_IMMORTAL)) {
        dam = 0;
    }

    if (type != 3) {
        game().map.notice_see_hit(cn, co);
        co.notice_got_hit(cn, dam / 1000);
        cn.notice_did_hit(co, dam / 1000);
    }

    if (dam < 1) {
        return 0;
    }

    // give some EXPs to the attacker for a succesful blow:

    if (type != 2 && type != 3 && !noexp) {
        tmp = dam / 4000;
        if (tmp > 0 && cn) {
            tmp = cn.scale_exp(co, tmp);
            if (tmp > 0) {
                cn->points += tmp;
                cn->points_tot += tmp;
                cn.check_new_level();
            }
        }
    }

    if (type != 1) {
        if (dam < 10000) {
            Tile::at(co->x, co->y)->flags |= MF_GFX_INJURED;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else if (dam < 30000) {
            Tile::at(co->x, co->y)->flags |= MF_GFX_INJURED | MF_GFX_INJURED1;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else if (dam < 50000) {
            Tile::at(co->x, co->y)->flags |= MF_GFX_INJURED | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else {
            Tile::at(co->x, co->y)->flags |= MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        }
    }

    if (co->a_hp - dam < 500 && co->luck >= 100 && !(mf & MF_ARENA) && RANDOM(10000) < 5000 + co->luck) {
        co->a_hp = co->hp[ST_TOTAL] * 500;
        co->luck /= 2;
        co.log(0, "A god reached down and saved you from the killing blow. You must have done the gods a favor "
                  "sometime in the past!\n");
        game().map.area_log(co, Character(), co->x, co->y, 0,
                            "A god reached down and saved %s from the killing blow.\n", co->reference);
        co.show_effect(FX_GOODMAGIC);
        co.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
        co.transfer_to(co->temple_x, co->temple_y);
        co.show_effect(FX_GOODMAGIC);
        co.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);

        chlog(co.nr(), "Saved by the Gods (new luck=%d)", co->luck);
        co->player.times_saved++;

        cn.notice_did_kill(co);
        game().map.notice_see_kill(cn, co);

    } else {
        co->a_hp -= dam;
    }

    if (co->a_hp < 8000 && co->a_hp >= 500) {
        co.log(0, "You're almost dead... Give running a try!\n");
    }

    if (co->a_hp < 500) {
        game().map.area_log(cn, co, cn->x, cn->y, 0, "%s is dead!\n", co->reference);
        cn.log(0, "You killed %s.\n", co->reference);
        if (cn.is_invisible()) {
            co.log(0, "Oh dear, that blow was fatal. Somebody killed you...\n");
        } else {
            co.log(0, "Oh dear, that blow was fatal. %s killed you...\n", cn->name);
        }
        cn.notice_did_kill(co);
        game().map.notice_see_kill(cn, co);

        if (type != 2 && cn && !(mf & MF_ARENA) && !noexp) {
            tmp = co.score();
            rank = co.rank();

            if (!co->skill[SK_MEDIT][ST_BARE]) {
                for (auto [slot, it] : co.spells()) {
                    if (it->temp == SK_PROTECT || it->temp == SK_ENHANCE || it->temp == SK_BLESS) {
                        tmp += tmp / 5;
                    }
                }
            }
        }
        co.die(cn);

        if (type != 2 && cn && cn != co && !(mf & MF_ARENA) && !noexp) {
            cn.give_exp(tmp, 1, rank);
        }

        cn->cerrno = ERR_SUCCESS;
    } else {
        if (type == 0 && co->gethit_dam > 0) {
            cn.hurt(co, RANDOM(co->gethit_dam) + 1, 3);
        }
    }

    return dam / 1000;
}

void Character::attack(Character co, int surround) const
{
    Character cn = *this;
    int hit, dam = 0, die, m, odam = 0;
    int chance, s1, s2, bonus = 0, diff;

    if (!cn.may_attack(co, 1)) {
        chlog(cn.nr(), "Prevented from attacking %s (%d)", co->name, co.nr());
        cn->attack_cn = 0;
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (co.has(CF_STONED)) {
        cn->attack_cn = 0;
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->current_enemy != co.nr()) {
        cn->current_enemy = co.nr(); // reset current_enemy whenever char does something different !!!

        chlog(cn.nr(), "Attacks %s (%d)", co->name, co.nr());
    }

    add_enemy(co, cn);

    s1 = cn.fight_skill();
    s2 = co.fight_skill();

    if (globals()->flags & GF_MAYHEM) {
        s1 += cn.rules().fight.mayhem_bonus;
        s2 += co.rules().fight.mayhem_bonus;
    }

    s1 += cn.rules().fight.luck_penalty(cn);
    s2 += co.rules().fight.luck_penalty(co);

    if (!co.is_facing(cn)) {
        s2 -= 10;
    }
    if (co.is_back(cn)) {
        s2 -= 10;
    }

    if (co->stunned || !co->attack_cn) {
        s2 -= 10;
    }

    diff = s1 - s2;

    if (diff < -40) {
        chance = 1;
        bonus = -16;
    } else if (diff < -36) {
        chance = 2;
        bonus = -8;
    } else if (diff < -32) {
        chance = 3;
        bonus = -4;
    } else if (diff < -28) {
        chance = 4;
        bonus = -2;
    } else if (diff < -24) {
        chance = 5;
        bonus = -1;
    } else if (diff < -20) {
        chance = 6;
    } else if (diff < -16) {
        chance = 7;
    } else if (diff < -12) {
        chance = 8;
    } else if (diff < -8) {
        chance = 9;
    } else if (diff < -4) {
        chance = 10;
    } else if (diff < 0) {
        chance = 11;
    } else if (diff == 0) {
        chance = 12;
    } else if (diff < 4) {
        chance = 13;
    } else if (diff < 8) {
        chance = 14;
    } else if (diff < 12) {
        chance = 15;
    } else if (diff < 16) {
        chance = 16;
        bonus = 1;
    } else if (diff < 20) {
        chance = 17;
        bonus = 2;
    } else if (diff < 24) {
        chance = 18;
        bonus = 3;
    } else if (diff < 28) {
        chance = 19;
        bonus = 4;
    } else if (diff < 32) {
        chance = 19;
        bonus = 5;
    } else if (diff < 36) {
        chance = 19;
        bonus = 10;
    } else if (diff < 40) {
        chance = 19;
        bonus = 15;
    } else {
        chance = 19;
        bonus = 20;
    }

    /* chance=get_fight_skill(cn)*12/get_fight_skill(co);

	   if (chance<1) chance=1;
	   if (chance>19) chance=19; */

    die = RANDOM(20) + 1;
    if (die <= chance) {
        hit = 1;
    } else {
        hit = 0;
    }

    if (hit) {
        dam = cn->weapon + RANDOM(6) + 1;
        if (cn->attrib[AT_STREN][ST_TOTAL] > 3) {
            dam += RANDOM(cn->attrib[AT_STREN][ST_TOTAL] / 2);
        }
        if (die == 2) {
            dam += RANDOM(6) + 1;
        }
        if (die == 1) {
            dam += RANDOM(6) + RANDOM(6) + 2;
        }
        odam = dam;
        dam += bonus;

        if (cn.rules().fight.weapon_wears) {
            cn.damage_weapon(dam);
        }

        dam = co.hurt(cn, dam, 0);

        if (dam < 1) {
            game().map.area_sound(co, Character(), co->x, co->y, cn.sound_of(SND_HIT_NO_DAMAGE));
            co.hear_sound(cn.sound_of(SND_HIT_NO_DAMAGE));
        } else {
            game().map.area_sound(co, Character(), co->x, co->y, cn.sound_of(SND_HIT));
            co.hear_sound(cn.sound_of(SND_HIT));
        }
        if (surround && cn->skill[SK_SURROUND][ST_BARE]) {
            m = XY2M(cn->x, cn->y);
            if ((co = Character((int)Tile(m + 1)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][ST_TOTAL] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m - 1)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][ST_TOTAL] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m + MAPX)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][ST_TOTAL] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m - MAPX)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][ST_TOTAL] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
        }
    } else {
        game().map.area_sound(co, Character(), co->x, co->y, cn.sound_of(SND_MISS));
        co.hear_sound(cn.sound_of(SND_MISS));

        game().map.notice_see_miss(cn, co);
        co.notice_got_miss(cn);
        cn.notice_did_miss(co);
    }
}

/* Check if cn may attack co. if (msg), tell cn if not. */
bool Character::may_attack(Character co, bool msg) const
{
    Character cn = *this;
    int m1, m2;

    if (!Character(cn.nr()).sane() || !Character(co.nr()).sane()) {
        return 1;
    }

    // unsafe gods may attack anyone
    if (cn.is_god() && !cn.has(CF_SAFE)) {
        return 1;
    }

    // unsafe gods may be attacked by anyone!
    if (co.is_god() && !co.has(CF_SAFE)) {
        return 1;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (Character master = cn.rules().fight.fights_for(cn); !(master == cn)) {
        cn = master;
        if (!Character(cn.nr()).sane()) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // NPCs may attack anyone, anywhere
    if (!cn.rules().fight.pvp) {
        return 1;
    }

    // Check for NOFIGHT
    m1 = XY2M(cn->x, cn->y);
    m2 = XY2M(co->x, co->y);
    if ((Tile(m1)->flags | Tile(m2)->flags) & MF_NOFIGHT) {
        if (msg) {
            cn.log(0, "You can't attack anyone here!\n");
        }
        return 0;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (Character master = co.rules().fight.fights_for(co); !(master == co)) {
        co = master;
        if (!Character(co.nr()).sane()) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // Check for plr-npc (OK)
    if (!co.rules().fight.pvp) { /* the attacker follows them: checked above */
        return 1;
    }

    // Both are players. Check for Arena (OK)
    if (Tile(m1)->flags & Tile(m2)->flags & MF_ARENA) {
        return 1;
    }

    // Check if aggressor is purple
    if (!Character(cn.nr()).is_purple()) {
        if (msg) {
            cn.log(0, "You can't attack other players! You're not a follower of the Purple One.\n");
        }
        return 0;
    }

    // Check if victim is purple
    if (!Character(co.nr()).is_purple()) {
        if (msg) {
            cn.log(0, "You can't attack %s! %s's not a follower of the Purple One.\n", co->name,
                   Character(co.nr()).is_female() ? "She" : "He");
        }
        return 0;
    }

    // See if the ranks match:
    /*if (Character(cn).rank()<9 && Character(co).rank()>=9) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. %s is an officer, but you are not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (Character(cn).rank()>=9 && Character(co).rank()<9) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. You are an officer, but %s is not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (Character(cn).rank()<20 && Character(co).rank()>=20) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. %s is of noble birth, but you are not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (Character(cn).rank()>=20 && Character(co).rank()<20) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. You are of noble birth, but %s is not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (Character(cn).rank()<9 && abs(Character(cn).rank()-Character(co).rank())>3) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. The rank difference is too large.\n", Character(co)->name);
	        return 0;
	   }
	   if (Character(cn).rank()<20 && abs(Character(cn).rank()-Character(co).rank())>5) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. The rank difference is too large.\n", Character(co)->name);
	        return 0;
	   }*/

    if (abs(cn.rank() - co.rank()) > 3) {
        if (msg) {
            cn.log(0, "You're not allowed to attack %s. The rank difference is too large.\n", co->name);
        }
        return 0;
    }

    return 1;
}

void Character::check_new_level() const
{
    Character cn = *this;
    int hp = 0, end = 0, mana = 0, diff, rank, temp, n;

    if (!Character(cn.nr()).is_player()) {
        return;
    }

    rank = cn.rank();

    if (cn->player.rank_bonus < rank) {
        if (cn->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR)) {
            hp = 15;
            end = 10;
            mana = 5;
        }
        if (cn->kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR | KIN_SEYAN_DU)) {
            hp = 10;
            end = 10;
            mana = 10;
        }
        if (cn->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) {
            hp = 5;
            end = 10;
            mana = 15;
        }
        if (hp == 0) {
            return;
        }

        diff = rank - cn->player.rank_bonus;
        cn->player.rank_bonus = rank;

        if (diff == 1) {
            cn.log(0, "You rose a level! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                   hp * diff, end * diff, mana * diff);
        } else {
            cn.log(0, "You rose %d levels! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                   diff, hp * diff, end * diff, mana * diff);
        }
        /* CS, 991203: Announce the player's new rank */
        temp = (cn->kindred & KIN_PURPLE) ? CT_PRIEST : CT_LGUARD;
        // Find a character with appropriate template
        for (n = 1; n < MAXCHARS; n++) {
            if (Character(n)->used != USE_ACTIVE) {
                continue;
            }
            if (Character(n).is_body()) {
                continue;
            }
            if (Character(n)->temp == temp) {
                break;
            }
        }
        // Have him yell it out
        if (n < MAXCHARS) {
            char message[100];
            sprintf(message, "Hear ye, hear ye! %s has attained the rank of %s!", cn->name, rank_name[rank]);
            Character(n).shout(message);
        }

        cn->hp[ST_PRESET] = hp * rank;
        cn->end[ST_PRESET] = end * rank;
        cn->mana[ST_PRESET] = mana * rank;

        cn.update();
    }
}

/* CS, 000209: Remember PvP attacks */
void Character::remember_pvp(Character co) const
{
    Character cn = *this;
    int mf;
    mf = Tile::at(cn->x, cn->y)->flags;
    if (mf & MF_ARENA) {
        return; // Arena attacks don't count
    }
    /* Substitute masters for companions, some sanity checks */
    if (!Character(cn.nr()).sane_used()) {
        return;
    }
    cn = cn.rules().fight.answers_for(cn);
    if (!(Character(cn.nr()).sane() && cn.rules().fight.pvp)) {
        return;
    }
    if (!Character(cn.nr()).is_purple()) {
        return;
    }

    if (!Character(co.nr()).sane_used()) {
        return;
    }
    co = co.rules().fight.answers_for(co);
    if (!(Character(co.nr()).sane() && co.rules().fight.pvp)) {
        return;
    }

    if (cn == co) {
        return;
    }

    cn->player.attack_time = globals()->ticker;
    cn->player.attack_victim = co.nr();
}
