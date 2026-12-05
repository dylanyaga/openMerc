/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/skills/ability.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

class RepairSkill final : public Skill {
  public:
    void use(Character c) const override;
};

class WarcrySkill final : public Skill {
  public:
    void use(Character c) const override;

  private:
    /* the warcry on target: 1 = it was frightened */
    int frighten(Character c, Character target, int power) const;
};

} // namespace

int Character::add_spell(Item in) const
{
    Character cn = *this;
    int n, in2, weak = 999, weakest = 99;
    int m;

    m = XY2M(cn->x, cn->y);
    if (Tile(m)->flags & CF_NOMAGIC) {
        return 0;
    }

    // overwrite spells if same spell is cast twice and the new spell is more powerfull
    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = cn->spell[n]) != 0) {
            if (Item(in2)->temp == in->temp) {
                if (in->power < Item(in2)->power && Item(in2)->active > minutes(1)) {
                    in->used = USE_EMPTY;
                    return 0;
                }
                Item(in2)->used = USE_EMPTY;
                break;
            }
        }
    }

    if (n == 20) {
        for (n = 0; n < MAXSPELL; n++) {
            if (!(in2 = cn->spell[n])) {
                break;
            }
            if (Item(in2)->power < (unsigned int)weak) {
                weak = Item(in2)->power;
                weakest = n;
            }
        }
        if (n == 20) // overwrite weakest spell if it is weaker than the new spell
        {
            if (weak < 999 && (unsigned int)weak < in->power) {
                n = weakest;
                if ((in2 = cn->spell[n]) != 0) {
                    Item(in2)->used = USE_EMPTY;
                }
            } else {
                in->used = USE_EMPTY;
                return 0;
            }
        }
    }

    cn->spell[n] = in.nr();
    in->carried = cn.nr();

    cn.update();

    return 1;
}

void Character::spell_from_item(Item in2) const
{
    Character cn = *this;
    int n;

    if (cn.has(CF_NOMAGIC)) {
        cn.log(0, "The magic didn't work! Must be external influences.\n");
        return;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, "skill_from_item");
    if (!spell_item) {
        return;
    }

    copy_text(Item(spell_item.nr())->name, in2->name);
    Item(spell_item.nr())->flags |= IF_SPELL;

    Item(spell_item.nr())->armor[1] = in2->armor[1];
    Item(spell_item.nr())->weapon[1] = in2->weapon[1];

    Item(spell_item.nr())->hp[IB_ACTIVE] = in2->hp[IB_ACTIVE];
    Item(spell_item.nr())->end[IB_ACTIVE] = in2->end[IB_ACTIVE];
    Item(spell_item.nr())->mana[IB_ACTIVE] = in2->mana[IB_ACTIVE];
    Item(spell_item.nr())->sprite_override = in2->sprite_override;

    for (n = 0; n < MAXATTRIB; n++) {
        Item(spell_item.nr())->attrib[n][IB_ACTIVE] = in2->attrib[n][IB_ACTIVE];
    }
    for (n = 0; n < MAXSKILL; n++) {
        Item(spell_item.nr())->skill[n][IB_ACTIVE] = in2->skill[n][IB_ACTIVE];
    }

    if (WeaponData(in2).spellsprite()) {
        Item(spell_item.nr())->sprite[1] = WeaponData(in2).spellsprite();
    } else {
        Item(spell_item.nr())->sprite[1] = 93;
    }
    Item(spell_item.nr())->duration = Item(spell_item.nr())->active = in2->duration;
    if (WeaponData(in2).spelltemp()) {
        Item(spell_item.nr())->temp = WeaponData(in2).spelltemp();
    } else {
        Item(spell_item.nr())->temp = 101;
    }
    Item(spell_item.nr())->power = in2->power;

    if (!cn.add_spell(spell_item)) {
        cn.log(1, "Magical interference neutralised the %s's effect.\n", Item(spell_item.nr())->name);
        return;
    }
    cn.log(1, "You feel changed.\n");

    cn.hear_sound(cn.sound_of(SND_CAST));
}

int WarcrySkill::frighten(Character c, Character target, int power) const
{
    int n;

    // dont affect good NPCs unless they're a direct target
    if (c->attack_cn != target.nr() && target->alignment == 10000) {
        return 0;
    }

    // dont attack those we may not attack anyway
    if (!c.may_attack(target, 0)) {
        return 0;
    }

    // ignore those whose resistance is greater than our skill
    if (power < target->skill[SK_RESIST][ST_TOTAL]) {
        return 0;
    }

    // ignore those we grouped with
    for (n = 1; n < 10; n++) {
        if (c.data(n) == target.nr()) {
            return 0;
        }
    }

    // ignore the immortals
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    if (!target.is_ignoring_spells()) {
        target.notice_got_hit(c, 0);
    }

    Item stun = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!stun) {
        return 0;
    }

    copy_text(stun->name, "War-Stun");
    stun->flags |= IF_SPELL;
    stun->sprite[1] = 91;
    stun->duration = stun->active = seconds(3);
    stun->temp = SK_WARCRY2;
    stun->power = power;

    target.add_spell(stun);

    Item cry = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!cry) {
        return 0;
    }

    copy_text(cry->name, "Warcry");
    cry->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        cry->attrib[n][IB_ACTIVE] = -15;
    }
    cry->sprite[1] = 89;
    cry->duration = cry->active = minutes(1);
    cry->temp = SK_WARCRY;
    cry->power = power / 2;

    target.add_spell(cry);

    chlog(c.nr(), "Cast Warcry on %s", target->name);

    target.show_effect(FX_EVILMAGIC);

    return 1;
}

void WarcrySkill::use(Character c) const
{
    int power, xf, yf, xt, yt, x, y, hit = 0, miss = 0;

    if (c->a_end < 150 * 1000) {
        c.log(0, "You're too exhausted!\n");
        return;
    }

    c->a_end -= 150 * 1000;

    power = c->skill[SK_WARCRY][ST_TOTAL];

    xf = max(1, c->x - 10);
    yf = max(1, c->y - 10);
    xt = min(MAPX - 1, c->x + 10);
    yt = min(MAPY - 1, c->y + 10);

    for (x = xf; x < xt; x++) {
        for (y = yf; y < yt; y++) {
            if (Character co = Tile::at(x, y).character()) {
                if (frighten(c, co, power)) {
                    /* CS, 000209: Remember PvP attacks */
                    c.remember_pvp(co);
                    co.log(0, "You hear %s's warcry. You feel frightened and immobilized.\n", c->name);
                    hit++;
                } else {
                    co.log(0, "You hear %s's warcry.\n", c->name);
                    miss++;
                }
            }
        }
    }
    c.log(1, "You cry out loud and clear. You affected %d of %d creatures in range.\n", hit, hit + miss);
}

void RepairSkill::use(Character c) const
{
    int chan, die;

    Item it((int)c->citem);
    if (!it || !it.sane()) { /* nothing, money (0x80000000 | amount) or a build marker */
        c.log(0, "Repair. Repair what?\n");
        return;
    }
    if (it->damage_state == 0) {
        c.log(0, "That isn't damaged.\n");
        return;
    }
    if (it->power > c->skill[SK_REPAIR][ST_TOTAL] || (it.has(IF_NOREPAIR))) {
        c.log(0, "That's too difficult for you.\n");
        return;
    }
    if ((unsigned int)c->a_end < it->power * 1000) {
        c.log(0, "You're too exhausted to repair that.\n");
        return;
    }
    c->a_end -= it->power * 1000;

    if (it->power) {
        chan = c->skill[SK_REPAIR][ST_TOTAL] * 15 / it->power;
    } else {
        chan = 18;
    }
    if (chan < 0) {
        chan = 0;
    }
    if (chan > 18) {
        chan = 18;
    }

    die = RANDOM(20);

    if (die <= chan) {
        Item fresh = Item::create(it->temp);
        if (!fresh) {
            c.log(0, "You failed.\n");
            return;
        }
        it->used = USE_EMPTY;
        c->citem = fresh.nr();
        fresh->carried = c.nr();
        c.log(1, "Success!\n");
    } else {
        c.log(0, "You failed.\n");
        c.damage_held(1000000); // make sure it reaches the next state
        if (die - chan > 3) {
            c.damage_held(1000000);
        }
        if (die - chan > 6) {
            c.damage_held(1000000);
        }
    }
    chlog(c.nr(), "Cast Repair");
}

void Character::remove_spells() const
{
    Character cn = *this;

    for (auto [slot, it] : cn.spells()) {
        it->used = USE_EMPTY;
        cn->spell[slot] = 0;
    }
    cn.update();
}

int Character::is_facing(Character co) const
{
    Character cn = *this;
    int ok = 0;

    switch (cn->dir) {
    case DX_RIGHT:
        if (cn->x + 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_LEFT:
        if (cn->x - 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (cn->x == co->x && cn->y - 1 == co->y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (cn->x == co->x && cn->y + 1 == co->y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

int Character::is_back(Character co) const
{
    Character cn = *this;
    int ok = 0;

    switch (cn->dir) {
    case DX_LEFT:
        if (cn->x + 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_RIGHT:
        if (cn->x - 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (cn->x == co->x && cn->y - 1 == co->y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (cn->x == co->x && cn->y + 1 == co->y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

static void nomagic(Character cn)
{
    cn.log(0, "Your magic fails. You seem to be unable to cast spells.\n");
}

/* Look up skills by name. Return the index of the skill in skilltab or -1 if not found.
   The matching algorithm tries to be very tolerant: It succeeds when either of the words
   ends or hits a blank with no discrepancy found so far.
   For compatibility reasons, it also decodes numeric skill values. */
int skill_lookup(char *name)
{
    int n, j;
    char *p, *q;

    if (*name == '\0') {
        return -1; // empty string does not match
    }
    if (name[0] == '0' && name[1] == '\0') {
        return 0; // special case: "0".
    }
    n = atoi(name); // try numeric
    if (!SANESKILL(n)) {
        return -1; // bad numeric
    }
    if (n > 0) {
        return n; // good numeric
    }
    // try alpha
    for (j = 0; j < MAXSKILL; j++) {
        for (p = name, q = skilltab[j].name; 1; p++, q++) {
            if (*p == '\0' || *q == '\0' || *q == ' ') {
                return j;
            }
            if (tolower(*p) != tolower(*q)) {
                break;
            }
        }
    }
    // fallen out of loop: not found
    return -1;
}

int Spell::cast(Character caster, Character target, int power) const
{
    return 0;
}

void PassiveSkill::use(Character c) const
{
    c.log(0, "%s", note_);
}

namespace {

const RepairSkill repair_skill{};
const WarcrySkill warcry_skill{};

const PassiveSkill lock{
        "You cannot use this skill directly. Hold a lock-pick under your mouse cursor and click on the door.\n"};
const PassiveSkill immunity{"You use this skill automatically when someone casts evil spells on you.\n"};
const PassiveSkill when_still{"You use this skill automatically when you stand still.\n"};
const PassiveSkill when_fighting{"You use this skill automatically when you fight.\n"};
const PassiveSkill when_casting{"You use this skill automatically when you cast spells.\n"};

struct AbilityRow {
    int nr;
    const Ability *ability;
};

const AbilityRow ability_rows[] = {
        {SK_LIGHT, &light_spell},
        {SK_PROTECT, &protect_spell},
        {SK_ENHANCE, &enhance_spell},
        {SK_BLESS, &bless_spell},
        {SK_CURSE, &curse_spell},
        {SK_IDENT, &identify_spell},
        {SK_BLAST, &blast_spell},
        {SK_REPAIR, &repair_skill},
        {SK_LOCK, &lock},
        {SK_RECALL, &recall_spell},
        {SK_STUN, &stun_spell},
        {SK_DISPEL, &dispel_spell},
        {SK_WIMPY, &wimpy_spell},
        {SK_HEAL, &heal_spell},
        {SK_GHOST, &ghost_spell},
        {SK_MSHIELD, &magic_shield_spell},
        {SK_IMMUN, &immunity},
        {SK_REGEN, &when_still},
        {SK_REST, &when_still},
        {SK_MEDIT, &when_still},
        {SK_DAGGER, &when_fighting},
        {SK_SWORD, &when_fighting},
        {SK_AXE, &when_fighting},
        {SK_STAFF, &when_fighting},
        {SK_TWOHAND, &when_fighting},
        {SK_SURROUND, &when_fighting},
        {SK_CONCEN, &when_casting},
        {SK_WARCRY, &warcry_skill},
};

} // namespace

const Ability *ability(int nr)
{
    for (const AbilityRow &r : ability_rows) {
        if (r.nr == nr) {
            return r.ability;
        }
    }
    return nullptr;
}

const Spell *spell(int nr)
{
    return dynamic_cast<const Spell *>(ability(nr));
}

void Character::use_skill(int nr) const
{
    Character cn = *this;
    const Ability *a;

    //      cn->errno=ERR_FAILED;        // will be overriden later if another result is desired

    if (nr < 0 || nr >= MAXSKILL || !cn->skill[nr][ST_BARE]) { /* skill_target2 is stored state: check it here too */
        cn.log(0, "You cannot use this skill/spell.\n");
        return;
    }

    a = ability(nr);
    if (!a) {
        cn.log(0, "You cannot use this skill/spell.\n");
        return;
    }
    if (a->magic() && cn.has(CF_NOMAGIC)) {
        nomagic(cn);
        return;
    }
    a->use(cn);
}
