/*
 * Item kinds (game/items/kinds/item_kind.h): scrolls and the gods' weapons.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/skills/spell.h"
#include "game/items/item_data.h"
#include "game/skills/ability.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"

namespace {

/* a scroll that raises something of its reader's; it is used up when it does */
class RaiseScrollKind final : public ItemKind {
  public:
    /* raises it and tells c; false: it can't (c is told why) */
    using Raise = bool (*)(Character c, Item it);
    constexpr explicit RaiseScrollKind(Raise raise) : raise_(raise)
    {}
    int use(Character c, Item it) const override;

  private:
    Raise raise_;
};

} // namespace

int RaiseScrollKind::use(Character c, Item it) const
{
    if (!raise_(c, it)) {
        return 0;
    }

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

static bool skill_scroll_raise(Character c, Item it)
{
    int nr, pts, v;

    nr = ScrollData(it).skill();

    if (c->skill[nr][ST_BARE]) {
        if (ScrollData(it).newonly()) {
            c.log(0, "You already know %s.\n", skilltab[nr].name);
            return false;
        }
        v = c->skill[nr][ST_BARE];
        if (v >= c->skill[nr][ST_MAX]) {
            c.log(0, "You cannot raise %s any higher.\n", skilltab[nr].name);
            return false;
        }
        c.log(1, "Raised %s by one.\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to raise %s by one", skilltab[nr].name);
        pts = RaiseCost::skill(v, c->skill[nr][ST_DIFFICULTY]);
        c->points_tot += pts;
        c->skill[nr][ST_BARE]++;

        c.check_new_level();
    } else if (!c->skill[nr][ST_MAX]) {
        c.log(0, "This scroll teaches %s, which you cannot learn.\n", skilltab[nr].name);
        return false;
    } else {
        c->skill[nr][ST_BARE] = 1;
        c.log(1, "You learned %s!\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to learn %s", skilltab[nr].name);
    }

    return true;
}

static bool attrib_scroll_raise(Character c, Item it)
{
    int nr, pts, v;

    nr = ScrollData(it).attrib();

    v = c->attrib[nr][ST_BARE];
    if (v >= c->attrib[nr][ST_MAX]) {
        c.log(0, "You cannot raise %s any higher.\n", at_name[nr]);
        return false;
    }
    c.log(1, "Raised %s by one.\n", at_name[nr]);
    chlog(c.nr(), "Used scroll to raise %s by one", at_name[nr]);

    pts = RaiseCost::attrib(v, c->attrib[nr][ST_DIFFICULTY]);
    c->points_tot += pts;
    c->attrib[nr][ST_BARE]++;

    c.check_new_level();

    return true;
}

/* raises a pool (hitpoints, endurance, mana; name: in the texts) by the
   scroll's amount, paying its raise cost into the reader's experience */
static bool raise_pool(Character c, Item it, const char *name, const Stat &stat)
{
    int am, pts = 0, v, n;

    am = ScrollData(it).amount();

    v = stat.bare(c);
    if (v >= stat.maximum(c)) {
        c.log(0, "You cannot raise %s any higher.\n", name);
        return false;
    }
    c.log(1, "Raised %s by %d.\n", name, am);
    chlog(c.nr(), "Used scroll to raise %s by %d", name, am);

    for (n = 0; n < am; n++) {
        pts += stat.cost(n + v, stat.difficulty(c));
    }
    c->points_tot += pts;
    stat.set_bare(c, v + am);

    c.check_new_level();

    return true;
}

static bool hp_scroll_raise(Character c, Item it)
{
    static const HpStat stat;
    return raise_pool(c, it, "Hitpoints", stat);
}

static bool end_scroll_raise(Character c, Item it)
{
    static const EndStat stat;
    return raise_pool(c, it, "Endurance", stat);
}

static bool mana_scroll_raise(Character c, Item it)
{
    static const ManaStat stat;
    return raise_pool(c, it, "Mana", stat);
}

static void spell_scroll_look(Character c, Item it)
{
    int n;

    c.log(1, "%s\n", it->description);

    n = SpellData(it).charges();

    c.log(1, "There are %d charge%s left.\n", n, n == 1 ? "s" : "");
}

static int spell_scroll_use(Character c, Item it)
{
    int spell, power, charges, ret;

    spell = SpellData(it).spell();
    power = SpellData(it).power();
    charges = SpellData(it).charges();

    if (!charges) {
        c.log(0, "Nothing happened!\n");
        return 0;
    }

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return 0;
    }

    if (spell == SK_CURSE || spell == SK_STUN) {
        if (!c.may_attack(target, 1)) {
            chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
            return 0;
        }
    } else if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    switch (spell) {
    case SK_LIGHT:
        ret = ::spell(SK_LIGHT)->cast(c, target, power);
        break;
    case SK_ENHANCE:
        ret = ::spell(SK_ENHANCE)->cast(c, target, power);
        break;
    case SK_PROTECT:
        ret = ::spell(SK_PROTECT)->cast(c, target, power);
        break;
    case SK_BLESS:
        ret = ::spell(SK_BLESS)->cast(c, target, power);
        break;
    case SK_MSHIELD:
        ret = ::spell(SK_MSHIELD)->cast(c, target, power);
        break;
    case SK_CURSE:
        if (c.chance_base(power, 10, target->skill[SK_RESIST][ST_TOTAL])) {
            ret = 1;
        } else {
            ret = ::spell(SK_CURSE)->cast(c, target, power);
        }
        break;
    case SK_STUN:
        if (c.chance_base(power, 12, target->skill[SK_RESIST][ST_TOTAL])) {
            ret = 1;
        } else {
            ret = ::spell(SK_STUN)->cast(c, target, power);
        }
        break;
    default:
        ret = 0;
    }

    if (ret) {
        charges--;
        SpellData(it).set_charges(charges);
        it->value /= 2;
        if (charges < 1) {
            return 1;
        }
    }

    return 0;
}

namespace {

/* a god's weapon: wielding it, one calls on the god. One who serves the god
   is protected (the weapon's spell) and gets a common weapon in its place;
   anyone else loses the weapon */
class GodWeaponKind final : public ItemKind {
  public:
    struct Parts {
        /* c serves this weapon's god */
        bool (*serves)(Character c);
        /* to one who calls without wielding it, to one who doesn't serve the
           god, and to one who does */
        const char *not_wielded;
        const char *how_dare;
        const char *protected_by;
    };
    constexpr explicit GodWeaponKind(const Parts &p) : p_(p)
    {}
    int use(Character c, Item it) const override;

  private:
    Parts p_;
};

} // namespace

int GodWeaponKind::use(Character c, Item it) const
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        c.log(0, "%s", p_.not_wielded);
        return 0;
    }

    if (!p_.serves(c)) {
        c.log(0, "%s", p_.how_dare);
        c.log(0, "Your weapon vanished.\n");
        c->worn[WN_RHAND] = 0;
        it->used = USE_EMPTY;
    } else {
        c.log(0, "%s", p_.protected_by);
        c.log(0, "He takes away His weapon and replaces it by a common one.\n");
        c.spell_from_item(it);
        it->used = USE_EMPTY;
        Item common = Item::create(WeaponData(it).replace());
        common->carried = c.nr();
        c->worn[WN_RHAND] = common.nr();
        common->flags |= IF_UPDATE;
    }

    return 1;
}

namespace {

/* raises a skill, or teaches it (item_magic.cpp) */
const RaiseScrollKind skill_scroll{skill_scroll_raise};
/* raises an attribute by one (item_magic.cpp) */
const RaiseScrollKind attrib_scroll{attrib_scroll_raise};
/* scroll of hitpoints */
const RaiseScrollKind hp_scroll{hp_scroll_raise};
/* scroll of endurance */
const RaiseScrollKind end_scroll{end_scroll_raise};
/* scroll of mana */
const RaiseScrollKind mana_scroll{mana_scroll_raise};
/* bless of Skua etc.: cast a spell (item_look.cpp, item_magic.cpp) */
const UserKind spell_scroll{{.use_by = spell_scroll_use, .look = spell_scroll_look}};
/* Skua's weapons: not for the purple */
const GodWeaponKind skua_weapon{{
        .serves = [](Character c) -> bool { return !c.is_purple(); },
        .not_wielded = "You cannot use Skua's weapon if you're not wielding it.\n",
        .how_dare = "How dare you to call on Skua to help you? Slave of the Purple One!\n",
        .protected_by = "You feel Skua's presence protect you.\n",
}};
/* the Purple One's weapons: purple only */
const GodWeaponKind purple_weapon{{
        .serves = [](Character c) -> bool { return c.is_purple(); },
        .not_wielded = "You cannot use the Purple One's weapon if you're not wielding it.\n",
        .how_dare = "How dare you to call on the Purple One to help you? Slave of Skua!\n",
        .protected_by = "You feel the Purple One's presence protect you.\n",
}};
} // namespace

const ItemKind &skill_scroll_kind = skill_scroll;
const ItemKind &attrib_scroll_kind = attrib_scroll;
const ItemKind &hp_scroll_kind = hp_scroll;
const ItemKind &end_scroll_kind = end_scroll;
const ItemKind &mana_scroll_kind = mana_scroll;
const ItemKind &spell_scroll_kind = spell_scroll;
const ItemKind &skua_weapon_kind = skua_weapon;
const ItemKind &purple_weapon_kind = purple_weapon;
