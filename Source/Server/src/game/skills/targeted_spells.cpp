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
 * The good spells on oneself or a chosen target (game/skills/targeted.h):
 * the buffs, which put a spell item on the target (BuffSpell, one cast()),
 * and heal.
 */
#include "core/server.h"
#include "Common/pictures.h"
#include "game/skills/abilities.h"
#include "game/skills/targeted.h"
#include "Common/spell_visuals.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

namespace {

/* what the spell item of a buff is */
struct BuffItem {
    /* the spell's name and its picture */
    const char *name;
    Picture picture;
    /* named in the log when no item could be made */
    const char *where;
    /* weakened to what the target can bear (spellpower) */
    bool capped = true;
    /* how long it lasts */
    int duration = minutes(10);
};

/* a good spell that puts a spell item on its target */
class BuffSpell final : public Spell {
  public:
    struct Parts {
        Targeted targeted;
        /* Spell::queue_flag() */
        int queue_flag = 0;
        BuffItem item;
        /* what it gives, on the item, at this power */
        void (*apply)(Item it, int power) = nullptr;
        /* set: instead of the usual power, duration and apply; the item's
           power, duration and what it gives from the caster's power; returns
           the power the target's Sense is held against */
        int (*fill)(Item it, Character c, int power) = nullptr;
    };

    constexpr explicit BuffSpell(const Parts &p) : p_(p)
    {}
    void use(Character c) const override
    {
        p_.targeted.use(*this, c);
    }
    int cost() const override
    {
        return p_.targeted.cost;
    }
    int cast(Character c, Character target, int power) const override;
    int scroll_cast(Character c, Character target, int power) const override
    {
        return cast(c, target, power);
    }
    int queue_flag() const override
    {
        return p_.queue_flag;
    }

  private:
    /* the item's power, duration and what it gives from the caster's power
       (race and moon change it); returns the power the target's Sense is
       held against */
    int fill(Item it, Character c, int power) const;

    Parts p_;
};

/* power, weakened to what target can bear (spellpower), saying so */
int capped_power(Character c, Character target, int power)
{
    int tmp;

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }
    return power;
}

int BuffSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create_or_log(IT_BLANK, p_.item.where);
    if (!spell_item) {
        return 0;
    }

    if (p_.item.capped) {
        power = capped_power(c, target, power);
    }

    copy_text(spell_item->name, p_.item.name);
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = (unsigned short)game().sprites.number(p_.item.picture);
    spell_item->temp = p_.targeted.skill;
    power = fill(spell_item, c, power);

    return p_.targeted.tell_good(c, target, power, [&](Character who) {
        if (!who.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    });
}

int BuffSpell::fill(Item it, Character c, int power) const
{
    if (p_.fill) {
        return p_.fill(it, c, power);
    }
    power = spell_race_mod(power, c->kindred);
    p_.apply(it, power);
    it->duration = it->active = p_.item.duration;
    it->power = power;
    return power;
}

/* a player casting light counts as talking (the flood check) */
bool light_opening(Character c)
{
    if (c.is_player()) {
        c->player.say_count += CNTSAY;
        if (c->player.say_count > MAXSAY) {
            c.log(0, "Oops, you're a bit too fast for me!\n");
            return false;
        }
    }
    return true;
}

const BuffSpell light{{
        .targeted = {.skill = SK_LIGHT,
                     .aim = Aim::any,
                     .cost = 5,
                     .exhaust = TICKS / 4,
                     .opening = light_opening,
                     .failed_seen = "%s tried to cast light on you but failed.\n",
                     .cast_on_you = "%s cast light on you.\n",
                     .felt = "You start to emit light.\n",
                     .felt_level = 1,
                     .seen = "%s starts to emit light.\n",
                     .seen_by_area = true,
                     .chlog_on = "Cast Light on %s",
                     .chlog_self = "Cast Light",
                     .visual = SPELL_VISUAL_LIGHT},
        .queue_flag = SP_LIGHT,
        .item = {.name = "Light",
                 .picture = Picture::light,
                 .where = "skill_light",
                 .capped = false,
                 .duration = minutes(30)},
        .apply = [](Item it, int power) { it->light[1] = min(250, power * 4); },
}};

const BuffSpell protect{{
        .targeted = {.skill = SK_PROTECT,
                     .cost = 15,
                     .exhaust = TICKS / 2,
                     .failed_seen = "%s tried to cast protect on you but failed.\n",
                     .cast_on_you = "%s cast protect on you.\n",
                     .felt = "You feel protected.\n",
                     .seen = "%s is now protected.\n",
                     .chlog_on = "Cast Protect on %s",
                     .chlog_self = "Cast Protect",
                     .visual = SPELL_VISUAL_PROTECT},
        .queue_flag = SP_PROTECT,
        .item = {.name = "Protection", .picture = Picture::protection, .where = "skill_protect"},
        .apply = [](Item it, int power) { it->armor[1] = power / 4 + 4; },
}};

const BuffSpell enhance{{
        .targeted = {.skill = SK_ENHANCE,
                     .cost = 15,
                     .exhaust = TICKS / 2,
                     .failed_seen = "%s tried to cast enhance weapon on you but failed.\n",
                     .cast_on_you = "%s cast enhance weapon on you.\n",
                     .felt = "Your weapon feels stronger.\n",
                     .seen = "%s's weapon is now stronger.\n",
                     .chlog_on = "Cast Enhance on %s",
                     .chlog_self = "Cast Enhance",
                     .visual = SPELL_VISUAL_ENHANCE},
        .queue_flag = SP_ENHANCE,
        .item = {.name = "Enhance Weapon", .picture = Picture::enhance_weapon, .where = "skill_enhance"},
        .apply = [](Item it, int power) { it->weapon[1] = power / 4 + 4; },
}};

const BuffSpell bless{{
        .targeted = {.skill = SK_BLESS,
                     .cost = 35,
                     .exhaust = TICKS,
                     .failed_seen = "%s tried to cast bless on you but failed.\n",
                     .cast_on_you = "%s cast bless on you.\n",
                     .felt = "You have been blessed.\n",
                     .seen = "%s was blessed.\n",
                     .chlog_on = "Cast Bless on %s",
                     .chlog_self = "Cast Bless",
                     .visual = SPELL_VISUAL_BLESS},
        .queue_flag = SP_BLESS,
        .item = {.name = "Bless", .picture = Picture::bless, .where = "skill_bless"},
        .apply =
                [](Item it, int power) {
                    for (int n = 0; n < MAXATTRIB; n++) {
                        it->attrib[n][IB_ACTIVE] = power / 5 + 3;
                    }
                },
}};

/* only on oneself; it lasts by power (race and moon change that) and is as
   strong as it lasts; the target's Sense is held against the caster's power */
const BuffSpell magic_shield{{
        .targeted = {.skill = SK_MSHIELD,
                     .aim = Aim::self,
                     .cost = 25,
                     .exhaust = seconds(3),
                     .cast_on_you = "%s cast magic shield on you.\n",
                     .felt = "Magic Shield active!\n",
                     .seen = "%s's Magic Shield activated.\n",
                     .chlog_on = "Cast Magic Shield on %s",
                     .chlog_self = "Cast Magic Shield",
                     .visual = SPELL_VISUAL_MSHIELD},
        .item = {.name = "Magic Shield", .picture = Picture::magic_shield, .where = "skill_mshield", .capped = false},
        .fill =
                [](Item it, Character c, int power) {
                    it->duration = it->active = spell_race_mod(power * 256, c->kindred);
                    it->armor[1] = it->active / 1024 + 1;
                    it->power = it->active / 256;
                    return power;
                },
}};

/* healing another is changed by race and moon, healing oneself isn't */
class HealSpell final : public Spell {
  public:
    constexpr explicit HealSpell(const Targeted &targeted) : targeted_(targeted)
    {}
    void use(Character c) const override
    {
        targeted_.use(*this, c);
    }
    int cost() const override
    {
        return targeted_.cost;
    }
    int queue_flag() const override
    {
        return SP_HEAL;
    }
    int cast(Character c, Character target, int power) const override
    {
        return targeted_.tell_good(c, target, power, [&](Character who) {
            if (who != c) {
                who->a_hp += spell_race_mod(power * 2500, c->kindred);
            } else {
                who->a_hp += power * 2500;
            }
            if (target->a_hp > to_milli(target->hp[ST_TOTAL])) {
                target->a_hp = to_milli(target->hp[ST_TOTAL]);
            }
            return true;
        });
    }

  private:
    Targeted targeted_;
};

const HealSpell heal{{
        .skill = SK_HEAL,
        .cost = 25,
        .exhaust = seconds(2),
        .failed_seen = "%s tried to cast heal on you but failed.\n",
        .cast_on_you = "%s cast heal on you.\n",
        .felt = "You have been healed.\n",
        .seen = "%s was healed.\n",
        .chlog_on = "Cast Heal on %s",
        .chlog_self = "Cast Heal",
        .visual = SPELL_VISUAL_HEAL,
}};

} // namespace

const Ability &light_spell = light;
const Ability &protect_spell = protect;
const Ability &enhance_spell = enhance;
const Ability &bless_spell = bless;
const Ability &magic_shield_spell = magic_shield;
const Ability &heal_spell = heal;
