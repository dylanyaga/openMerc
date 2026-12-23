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
 * Spell's own members and the one-off spells (game/skills/ability.h), each with
 * its own use().
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/skills/abilities.h"
#include "game/skills/spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "Common/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

int Spell::cast(Character caster, Character target, int power) const
{
    return 0;
}

int Spell::npc_cost(Character caster) const
{
    return cost();
}

namespace {

class IdentifySpell final : public Spell {
  public:
    void use(Character c) const override;
    int cost() const override
    {
        return 25;
    }
};

class RecallSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cost() const override
    {
        return 15;
    }
};

class DispelSpell final : public Spell {
  public:
    void use(Character c) const override;
    int queue_flag() const override
    {
        return SP_DISPEL;
    }
    int cost() const override
    {
        return 25;
    }
};

class WimpySpell final : public Spell {
  public:
    void use(Character c) const override;
};

class GhostSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cost() const override
    {
        return 45;
    }
};

} // namespace

/* a spell that hurts who carries it (temp = the spell item's), so taking it off helps them; SK_BLAST is the
   spell exhaustion's (add_exhaust) */
static bool harmful_spell(int temp)
{
    return temp == SK_CURSE || temp == SK_STUN || temp == SK_WARCRY_STUN || temp == SK_WARCRY_FEAR || temp == SK_BLAST;
}

void IdentifySpell::use(Character c) const
{
    int power;

    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, cost())) {
        return;
    }

    Item it = c.hand().item();
    Character target;
    if (it && it.sane()) {
        power = it->power;
    } else {
        if ((target = Character(c->skill_target1))) {
            power = target->skill[SK_RESIST][ST_TOTAL];
        } else {
            target = c;
            power = 10;
        }
        it = Item();
    }

    if (c.chance_base(c->skill[SK_IDENT][ST_TOTAL], 18, power)) {
        return;
    }

    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), "Cast Identify");

    if (it) {
        it.identify_to(c, 0);
        it->flags ^= IF_IDENTIFIED;
        if (!it.has(IF_IDENTIFIED)) {
            c.log(1, "Identify data removed from item.\n");
        }
        c.show_spell_visual(SPELL_VISUAL_IDENTIFY);
    } else {
        target.identify_to(c);
        target.show_effect(FX_GOODMAGIC);
        target.show_spell_visual(SPELL_VISUAL_IDENTIFY);
        if (target != c) {
            c.show_spell_visual(SPELL_VISUAL_IDENTIFY | SPELL_VISUAL_CASTER);
        }
    }

    add_exhaust(c, seconds(2));
    c.show_effect(FX_CASTERMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void RecallSpell::use(Character c) const
{
    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, cost())) {
        return;
    }
    if (chance(c, 18)) {
        return;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, "skill_recall");
    if (!spell_item) {
        return;
    }

    copy_text(spell_item->name, "Recall");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = 90;
    spell_item->duration = spell_item->active = max(TICKS / 2, 60 - (c->skill[SK_RECALL][ST_TOTAL] / 4));
    spell_item->temp = SK_RECALL;
    spell_item->power = c->skill[SK_RECALL][ST_TOTAL];
    RecallData(spell_item).set_x(c->temple_x);
    RecallData(spell_item).set_y(c->temple_y);

    if (!c.add_spell(spell_item)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
        return;
    }
    chlog(c.nr(), "Cast Recall");

    add_exhaust(c, TICKS);

    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(SPELL_VISUAL_RECALL);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void DispelSpell::use(Character c) const
{
    int in, n, pwr = 0, nr = -1;

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    /* Try removing curse from target */
    for (n = 0; n < MAXSPELL; n++) {
        if ((in = target->spell[n]) == 0) {
            continue;
        }
        if (Item(in)->temp == SK_CURSE) {
            nr = n;
            break;
        }
    }

    /* Try dispelling self */
    if (nr == -1 && target == c) {
        for (n = 0; n < MAXSPELL; n++) {
            in = target->spell[n];
            if (in == 0) {
                continue;
            }
            if (Item(in)->temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == MAXSPELL) {
            c.log(0, "But you aren't spelled!\n");
            return;
        }
    }

    /* Try dispelling someone else (but not curse) */
    if (nr == -1) {
        for (n = 0; n < MAXSPELL; n++) {
            in = target->spell[n];
            if (in == 0) {
                continue;
            }
            if (Item(in)->temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == MAXSPELL) {
            c.log(0, "%s isn't spelled!\n", target->name);
            return;
        }
        if (!c.may_attack(target, 1)) {
            chlog(c.nr(), "Prevented from dispelling %s\n", target->name);
            return;
        }
    }

    pwr = Item(in)->power;

    if (spellcost(c, cost())) {
        return;
    }

    if (c.chance_base(spell_race_mod(c->skill[SK_DISPEL][ST_TOTAL], c->kindred), 12, pwr)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_DISPEL][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast dispel magic on you but failed.\n", c->reference);
        }
        return;
    }

    if (Character other = Character(c->skill_target1)) {
        Item gone((int)other->spell[nr]);
        gone->used = USE_EMPTY;
        other->spell[nr] = 0;
        other.update();
        /* CS, 000209: Remember PvP attacks */
        if (gone->temp != SK_CURSE) {
            c.remember_pvp(other);
        }

        if (other->skill[SK_SENSE][ST_TOTAL] + 10 > c->skill[SK_DISPEL][ST_TOTAL]) {
            other.log(1, "%s cast dispel magic on you.\n", c->reference);
        } else {
            other.log(0, "%s has been removed.\n", gone->name);
        }
        c.log(1, "Removed %s from %s.\n", gone->name, other->name);
        if (gone->temp != SK_CURSE && !other.is_player()) {
            if (!other.is_ignoring_spells()) {
                other.notice_got_hit(c, 0);
            }
            c.notice_did_hit(other, 0);
        }
        other.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), "Cast Dispel on %s", other->name);
        other.show_effect(FX_GOODMAGIC);
        /* taking a good spell off someone else harms them: the pictures of a harmful spell */
        if (other == c || harmful_spell(gone->temp)) {
            other.show_spell_visual(SPELL_VISUAL_DISPEL);
            if (other != c) {
                c.show_spell_visual(SPELL_VISUAL_DISPEL | SPELL_VISUAL_CASTER);
            }
        } else {
            other.show_spell_visual(SPELL_VISUAL_DISPEL_HARM);
            c.show_spell_visual(SPELL_VISUAL_DISPEL_HARM_CAST);
        }
    } else {
        Item gone((int)c->spell[nr]);
        gone->used = USE_EMPTY;
        c->spell[nr] = 0;
        c.update();

        c.log(1, "%s has been removed.\n", gone->name);
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), "Cast Dispel");
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_DISPEL);
    }

    add_exhaust(c, seconds(2));

    c.show_effect(FX_CASTERMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void WimpySpell::use(Character c) const
{
    int n;

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            if (sp->temp == SK_WIMPY) {
                c.log(1, "Guardian Angel no longer active.\n");
                sp->used = USE_EMPTY;
                c->spell[n] = 0;
                c.update();
                chlog(c.nr(), "Removed Wimp");

                return;
            }
        }
    }

    if (pay_endurance(c, 20, "You're too exhausted to call on your Guardian Angel.\n")) {
        return;
    }

    Item angel = Item::create_or_log(IT_BLANK, "skill_wimp");
    if (!angel) {
        return;
    }

    copy_text(angel->name, "Guardian Angel");
    angel->flags |= IF_SPELL | IF_PERMSPELL;
    angel->hp[IB_WORN] = -1;
    angel->end[IB_WORN] = -1;
    angel->mana[IB_WORN] = -1;
    angel->sprite[1] = 94;
    angel->duration = angel->active = hours(2);
    angel->temp = SK_WIMPY;
    angel->power = c->skill[SK_WIMPY][ST_TOTAL];

    if (!c.add_spell(angel)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", angel->name);
        return;
    }
    c.log(1, "Guardian Angel active!\n");
    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), "Cast Wimp");

    c.show_effect(FX_CASTERMAGIC);
    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_GUARDIAN);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void GhostSpell::use(Character c) const
{
    int n, base = 0, tmp, pts = 0, z, m, idx;

    if (Character(c.nr()).is_building()) {
        c.log(0, "Not in build mode.\n");
        return;
    }

    if (c.is_player() && c->player.companion) {
        Character old = c.companion();
        if (old.sane() && old->npc_state.master == c.nr() && !old.is_body() && old->used != USE_EMPTY) {
            c.log(0, "You may not have more than one Ghost Companion (%d).\n", old.nr());
            return;
        }
    }

    Character target(c->skill_target1);
    if (c == target) {
        target = Character();
    }

    if (target && !c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (target && !c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (spellcost(c, cost())) {
        return;
    }

    /* CS, 000109: No GC in Gatekeeper's room */
    if (c->x >= 39 && c->x <= 47 && c->y >= 594 && c->y <= 601) {
        c.log(0, "You must fight this battle alone.\n");
        return;
    }

    if (chance(c, 15)) {
        if (target && c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_GHOST][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast ghost companion on you but failed.\n", c->reference);
            if (!target.is_ignoring_spells()) {
                target.notice_got_miss(c);
            }
        }
        return;
    }

    Character ghost = Character::create(CT_COMPANION, 1);
    if (!ghost.place_near(c->x, c->y)) {
        ghost->used = USE_EMPTY;
        c.log(0, "The ghost companion could not materialize.\n");
        return;
    }

    if (target) {
        if (!target.is_ignoring_spells()) {
            target.notice_got_hit(c, 0);
        }
        c.notice_did_hit(target, 0);
    }

    if (c.is_player()) {
        c->player.companion = ghost.nr();
    }

    base = (c->skill[SK_GHOST][ST_TOTAL] * 4) / 11;

    base = spell_race_mod(base, c->kindred);

    ghost->npc.rest_pos = 0;           // "reset experience earned" (sic: that counter is exp_earned)
    ghost->any.group = 65536 + c.nr(); // set group
    ghost->kindred &= ~(KIN_MONSTER);

    if (target) {
        ghost->attack_cn = target.nr();
        idx = target.nr() | (target.identity() << 16);
        ghost->npc_state.enemies[0] = idx; // add enemy to kill list
    }
    ghost->npc_state.master = c.nr();
    ghost->npc_state.follow_target = c.nr();
    if (c.is_player()) {
        ghost->npc.die_at = 0; // player GCs stay forever
    } else {
        ghost->npc.die_at = globals()->ticker + minutes(5); // NPC GCs stay only for 5 minutes
    }
    ghost->npc_state.no_see_master_time = globals()->ticker + COMPANION_TIMEOUT;

    copy_text(ghost->npc.say_kill, "#14#Yes! %s buys the farm!");
    copy_text(ghost->npc.say_enemy, "#13#Yahoo! An enemy! Prepare to die, %s!");
    copy_text(ghost->npc.say_death, "My successor will avenge me, %s!");
    ghost->npc.talkative = CharTemplate(CT_COMPANION)->npc.talkative;

    ghost->npc.death_talk = 33;

    for (n = 0; n < MAXATTRIB; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, ghost->attrib[n][ST_DIFFICULTY]);
        ghost->attrib[n][ST_BARE] = max(10, min(ghost->attrib[n][ST_MAX], tmp));
    }

    for (n = 0; n < MAXSKILL; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, ghost->skill[n][ST_DIFFICULTY]);
        if (ghost->skill[n][ST_MAX]) {
            ghost->skill[n][ST_BARE] = min(ghost->skill[n][ST_MAX], tmp);
        }
    }

    ghost->hp[ST_BARE] = max(50, min(ghost->hp[ST_MAX], base * 5));
    ghost->end[ST_BARE] = max(50, min(ghost->end[ST_MAX], base * 5));
    ghost->mana[ST_BARE] = 0;

    // calculate experience
    for (z = 0; z < MAXATTRIB; z++) {
        for (m = 10; m < ghost->attrib[z][ST_BARE]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < ghost->hp[ST_BARE]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < ghost->end[ST_BARE]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < ghost->mana[ST_BARE]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < MAXSKILL; z++) {
        for (m = 1; m < ghost->skill[z][ST_BARE]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    ghost->points_tot = pts;
    ghost->gold = 0;
    ghost->a_hp = 999999;
    ghost->a_end = 999999;
    ghost->a_mana = 999999;

    ghost->alignment = c->alignment / 2;
    ghost->alpha = 191; /* a quarter see-through: it is a ghost */
    ghost.show_spell_visual(SPELL_VISUAL_GHOST);

    if (ghost->attrib[AT_AGIL][ST_BARE] >= 90 && ghost->attrib[AT_STREN][ST_BARE] >= 90) // titanium
    {
        ghost->armor_bonus = 48 + 32;
        ghost->weapon_bonus = 40 + 32;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 72 && ghost->attrib[AT_STREN][ST_BARE] >= 72) //crystal
    {
        ghost->armor_bonus = 36 + 28;
        ghost->weapon_bonus = 32 + 28;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 40 && ghost->attrib[AT_STREN][ST_BARE] >= 40) //gold
    {
        ghost->armor_bonus = 30 + 24;
        ghost->weapon_bonus = 24 + 24;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 24 && ghost->attrib[AT_STREN][ST_BARE] >= 24) //steel
    {
        ghost->armor_bonus = 24 + 20;
        ghost->weapon_bonus = 16 + 20;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 16 && ghost->attrib[AT_STREN][ST_BARE] >= 16) //bronze
    {
        ghost->armor_bonus = 18 + 16;
        ghost->weapon_bonus = 8 + 16;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 12 && ghost->attrib[AT_STREN][ST_BARE] >= 12) //leather
    {
        ghost->armor_bonus = 12 + 12;
        ghost->weapon_bonus = 8 + 12;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 10 && ghost->attrib[AT_STREN][ST_BARE] >= 10) //cloth
    {
        ghost->armor_bonus = 6 + 8;
        ghost->weapon_bonus = 8 + 8;
    }

    xlog("Created %s (%d) with base %d as Ghost Companion for %s", ghost->name, ghost.nr(), base, c->reference);

    /* CS, 000109: Less chatty GC */
    if (target) {
        ghost.speak(ghost->npc.say_enemy, target->name);
    } else if (ghost.rank() < 6) // GC not yet Master Sergeant
    {
        ghost.speak("I shall defend you and obey your commands, %s. "
                    "I will WAIT, FOLLOW , be QUIET or ATTACK for you and tell you WHAT TIME. "
                    "You may also command me to TRANSFER my experience to you, though I'd rather you didn't.",
                    c->name);
    } else {
        ghost.speak("Thank you for creating me, %s!", c->name);
    }

    ghost.update();

    add_exhaust(c, seconds(4));

    ghost.show_effect(FX_GOODMAGIC);
    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(SPELL_VISUAL_GHOST | SPELL_VISUAL_CASTER);

    return;
}

namespace {

const IdentifySpell identify{};
const RecallSpell recall{};
const DispelSpell dispel{};
const WimpySpell wimpy{};
const GhostSpell ghost{};

} // namespace

const Ability &identify_spell = identify;
const Ability &recall_spell = recall;
const Ability &dispel_spell = dispel;
const Ability &wimpy_spell = wimpy;
const Ability &ghost_spell = ghost;
