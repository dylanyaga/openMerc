/*
 * GhostSpell (game/skills/spell/ghost/ghost_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/ghost/ghost_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

void GhostSpell::use(Character c) const
{
    int n, base = 0, tmp, pts = 0, z, m, idx;

    if (Character(c.nr()).is_building()) {
        c.log(0, "Not in build mode.\n");
        return;
    }

    if (c.is_player() && c.data(CHD_COMPANION)) {
        Character old = c.companion();
        if (old.sane() && old.data(CHD_MASTER) == c.nr() && !old.is_body() && old->used != USE_EMPTY) {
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
        c.set_data(CHD_COMPANION, ghost.nr());
    }

    base = (c->skill[SK_GHOST][ST_TOTAL] * 4) / 11;

    base = spell_race_mod(base, c->kindred);

    ghost.set_data(NPD_RESTPOS, 0);            // "reset experience earned" (sic: that counter is NPD_EXP)
    ghost.set_data(CHD_GROUP, 65536 + c.nr()); // set group
    ghost->kindred &= ~(KIN_MONSTER);

    if (target) {
        ghost->attack_cn = target.nr();
        idx = target.nr() | (target.identity() << 16);
        ghost.set_data(CHD_ENEMY1ST, idx); // add enemy to kill list
    }
    ghost.set_data(CHD_MASTER, c.nr());
    ghost.set_data(NPD_FOLLOW, c.nr());
    if (c.is_player()) {
        ghost.set_data(CHD_COMPANION, 0); // player GCs stay forever
    } else {
        ghost.set_data(CHD_COMPANION, globals()->ticker + minutes(5)); // NPC GCs stay only for 5 minutes
    }
    ghost.set_data(NPD_NOSEEMASTER, globals()->ticker + COMPANION_TIMEOUT);

    copy_text(ghost->text[0], "#14#Yes! %s buys the farm!");
    copy_text(ghost->text[1], "#13#Yahoo! An enemy! Prepare to die, %s!");
    copy_text(ghost->text[3], "My successor will avenge me, %s!");
    ghost.set_data(CHD_TALKATIVE, CharTemplate(CT_COMPANION)->data[CHD_TALKATIVE]);

    ghost.set_data(NPD_DEATHTALK, 33);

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
        ghost.speak(ghost->text[1], target->name);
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

    return;
}

namespace {

const GhostSpell ghost{};

} // namespace

const Ability &ghost_spell = ghost;
