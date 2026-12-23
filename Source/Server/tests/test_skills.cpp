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
 * Skills: the table mapping skill numbers to abilities and using them (game/skills/skill_driver.cpp), the steps spells
 * share (spell_steps.cpp: focus, immunity, race and moon, mana, exhaustion), the spells a character carries
 * (Character::add_spell), and the skills that aren't magic (skills.cpp: repair, warcry), on a blank world. The spells
 * themselves: test_spells.cpp and test_spells_utility.cpp.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "game/skills/ability.h"
#include "game/skills/skill.h"
#include "game/skills/skill_driver.h"
#include "game/skills/spell.h"

#include "spellcaster.h"

namespace {

using Ints = std::vector<int>;

} // namespace

/* ---- which skills can be used ---- */

TEST_CASE("skills: spells need magic, repair and warcry don't")
{
    for (int nr : {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_CURSE, SK_IDENT, SK_BLAST, SK_RECALL, SK_STUN,
                   SK_DISPEL, SK_WIMPY, SK_HEAL, SK_GHOST, SK_MSHIELD}) {
        INFO("skill ", nr);
        REQUIRE(ability(nr));
        CHECK(ability(nr)->magic());
        CHECK(spell(nr) == ability(nr));
    }
    for (int nr : {SK_REPAIR, SK_WARCRY}) {
        INFO("skill ", nr);
        REQUIRE(ability(nr));
        CHECK_FALSE(ability(nr)->magic());
        CHECK(dynamic_cast<const Skill *>(ability(nr)) != nullptr);
        CHECK(dynamic_cast<const PassiveSkill *>(ability(nr)) == nullptr);
        CHECK(spell(nr) == nullptr);
    }
}

TEST_CASE("skills: passive skills explain themselves; others can't be used")
{
    auto note = [](int nr) {
        const PassiveSkill *p = dynamic_cast<const PassiveSkill *>(ability(nr));
        REQUIRE(p);
        CHECK_FALSE(p->magic());
        return std::string(p->note());
    };
    for (int nr : {SK_REGEN, SK_REST, SK_MEDIT}) {
        CHECK(note(nr).find("stand still") != std::string::npos);
    }
    for (int nr : {SK_DAGGER, SK_SWORD, SK_AXE, SK_STAFF, SK_TWOHAND, SK_SURROUND}) {
        CHECK(note(nr).find("when you fight") != std::string::npos);
    }
    CHECK(note(SK_LOCK).find("lock-pick") != std::string::npos);
    CHECK(note(SK_IMMUN).find("evil spells") != std::string::npos);
    CHECK(note(SK_CONCEN).find("cast spells") != std::string::npos);
    CHECK(ability(SK_HAND) == nullptr);
    CHECK(ability(SK_BARTER) == nullptr);
    CHECK(ability(SK_WARCRY_STUN) == nullptr);
    CHECK(ability(-1) == nullptr);
    CHECK(spell(SK_HAND) == nullptr);
}

TEST_CASE("skills: using one that isn't known, doesn't exist or has no use of its own is refused")
{
    SpellWorld w;
    Mage mage;
    const std::string refused = "You cannot use this skill/spell.\n";

    CHECK(mage.cast(SK_BLESS).text == refused);
    mage.c->skill[SK_BLESS][ST_TOTAL] = 100; /* a bonus alone does not teach it */
    CHECK(mage.cast(SK_BLESS).text == refused);
    CHECK(mage.cast(-1).text == refused);
    CHECK(mage.cast(MAXSKILL).text == refused);
    set_skill(mage.c, SK_HAND, 100);
    CHECK(mage.cast(SK_HAND).text == refused);
    CHECK(mage.mana_spent() == 0);

    set_skill(mage.c, SK_BLESS, 100);
    mage.c->skill[SK_BLESS][ST_TOTAL] = 0; /* known, whatever its total is */
    CHECK(mage.cast(SK_BLESS).text == "You have been blessed.\n");
}

TEST_CASE("skills: who cannot do magic casts no spell, but can still repair")
{
    SpellWorld w;
    Mage mage;

    mage.c->flags |= CF_NOMAGIC;
    set_skill(mage.c, SK_BLESS, 100);
    set_skill(mage.c, SK_REPAIR, 100);
    CHECK(mage.cast(SK_BLESS).text == "Your magic fails. You seem to be unable to cast spells.\n");
    CHECK(mage.mana_spent() == 0);
    CHECK(mage.cast(SK_REPAIR).text == "Repair. Repair what?\n");
}

TEST_CASE("skills: using a passive skill says when it works")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_MEDIT, 1);
    CHECK(mage.cast(SK_MEDIT).text == "You use this skill automatically when you stand still.\n");
}

TEST_CASE("skills: the mana an NPC expects each spell to cost")
{
    /* what NPC brains weigh before trying a spell (try_spell, can_spell, help_friend's bless budget): each spell's own
       cost; Blast goes by the caster's skill */
    SpellWorld w;
    Character c = plain_npc("Priest");
    struct {
        int nr, cost;
    } fixed[] = {{SK_IDENT, 25}, {SK_CURSE, 35},  {SK_BLESS, 35}, {SK_ENHANCE, 15}, {SK_PROTECT, 15}, {SK_LIGHT, 5},
                 {SK_STUN, 20},  {SK_DISPEL, 25}, {SK_HEAL, 25},  {SK_GHOST, 45},   {SK_MSHIELD, 25}, {SK_RECALL, 15}};
    for (auto f : fixed) {
        INFO("spell ", f.nr);
        CHECK(c.spell_cost(f.nr) == f.cost);
    }
    for (int nr : {SK_WIMPY, SK_HAND, SK_REPAIR, -1}) {
        INFO("skill ", nr);
        CHECK(c.spell_cost(nr) == 9999);
    }
    for (int total : {0, 4, 5, 123, 250}) {
        c->skill[SK_BLAST][ST_TOTAL] = (unsigned char)total;
        CHECK(c.spell_cost(SK_BLAST) == total / 5);
    }
}

TEST_CASE("skills: an NPC marks its target with the queued spell's own bit")
{
    SpellWorld w;
    Character npc = plain_npc("Priest"), target = plain_npc("Target", ARENA_X + 2);
    struct {
        int nr;
        unsigned bit;
    } spells[] = {{SK_LIGHT, SP_LIGHT},
                  {SK_PROTECT, SP_PROTECT},
                  {SK_ENHANCE, SP_ENHANCE},
                  {SK_BLESS, SP_BLESS},
                  {SK_HEAL, SP_HEAL},
                  {SK_CURSE, SP_CURSE},
                  {SK_STUN, SP_STUN},
                  {SK_DISPEL, SP_DISPEL},
                  {SK_MSHIELD, 0},
                  {SK_GHOST, 0},
                  {SK_BLAST, 0}};
    for (auto s : spells) {
        INFO("spell ", s.nr);
        set_skill(npc, s.nr, 100);
        target->any.queued_spells = 0;
        CHECK(npc.as_npc().try_spell(target, s.nr) == 1);
        CHECK((unsigned)target->any.queued_spells == s.bit);
    }
}

/* ---- the steps spells share ---- */

TEST_CASE("the focus roll: up to the chance it holds, 18 at most and a roll of 0 always")
{
    SpellWorld w;
    Mage mage;
    auto holds = [&](int d20, int roll) {
        next_roll(roll);
        const int r = chance(mage.c, d20);
        CHECK(mage.hear().text == (r ? "You lost your focus!\n" : ""));
        const bool known_answer = r == 0 || r == -1;
        CHECK(known_answer);
        return r == 0;
    };

    CHECK(holds(10, 10));
    CHECK_FALSE(holds(10, 11));
    CHECK(holds(18, 18));
    CHECK_FALSE(holds(18, 19));
    CHECK_FALSE(holds(19, 19));
    CHECK_FALSE(holds(25, 19));
    CHECK(holds(0, 0));
    CHECK_FALSE(holds(0, 1));
    CHECK(holds(-5, 0));
}

TEST_CASE("the focus roll: bad luck costs a player a point, and another for each 500, an NPC nothing; good luck gives "
          "nothing")
{
    SpellWorld w;
    Mage mage;
    Character npc = plain_npc("Npc", ARENA_X + 2);
    /* the highest roll that holds */
    auto most = [](Character c, auto roll) {
        for (int n = 19; n >= 0; n--) {
            next_roll(n);
            if (roll(c) == 0) {
                return n;
            }
        }
        return -1;
    };
    auto plain = [&](Character c) {
        return most(c, [](Character who) { return chance(who, 12); });
    };
    auto against = [&](Character c) {
        return most(c, [](Character who) { return who.chance_base(100, 12, 100); });
    };
    struct {
        int luck, most;
    } rows[] = {{0, 12},    {5000, 12}, {-1, 11},   {-499, 11}, {-500, 10}, {-999, 10},
                {-1000, 9}, {-5000, 1}, {-5500, 0}, {-6000, 0}, {-50000, 0}};

    for (auto &r : rows) {
        INFO("luck ", r.luck);
        mage.c->luck = npc->luck = r.luck;
        CHECK(plain(mage.c) == r.most);
        CHECK(against(mage.c) == r.most);
        CHECK(plain(npc) == 12);
        CHECK(against(npc) == 12);
    }
}

TEST_CASE("the focus roll against a power: the die times the skill over the power; a power more than half above the "
          "skill is never overcome")
{
    SpellWorld w;
    Mage mage;
    auto holds = [&](int skill, int d20, int power, int roll) {
        next_roll(roll);
        const int r = mage.c.chance_base(skill, d20, power);
        CHECK(mage.hear().text == (r ? "You lost your focus!\n" : ""));
        return r == 0;
    };

    CHECK(holds(50, 10, 100, 5) == false); /* 100 is more than 75 */
    CHECK(holds(100, 10, 125, 8));
    CHECK_FALSE(holds(100, 10, 125, 9));
    CHECK(holds(100, 10, 150, 6));
    CHECK_FALSE(holds(100, 10, 150, 7));
    CHECK_FALSE(holds(100, 10, 151, 0));
    CHECK(holds(100, 10, 10, 18)); /* 100, but 18 at most */
    CHECK_FALSE(holds(100, 10, 10, 19));
    CHECK_FALSE(holds(19, 10, 10, 19)); /* 19 is too much already */
    CHECK(holds(1, 10, 0, 10));         /* a power of 0 counts as 1 */
    CHECK_FALSE(holds(1, 10, 0, 11));
    CHECK(holds(0, 10, 0, 0));
    CHECK_FALSE(holds(0, 10, 1, 0));
    CHECK(holds(151, 12, 226, 8)); /* half of an odd skill is rounded down */
    CHECK_FALSE(holds(151, 12, 227, 0));
}

TEST_CASE("immunity: half of it is taken from the power, which never falls below one")
{
    CHECK(spell_immunity(100, 0) == 100);
    CHECK(spell_immunity(100, 1) == 100);
    CHECK(spell_immunity(100, 2) == 99);
    CHECK(spell_immunity(100, 197) == 2);
    CHECK(spell_immunity(100, 198) == 1);
    CHECK(spell_immunity(100, 200) == 1);
    CHECK(spell_immunity(100, 255) == 1);
    CHECK(spell_immunity(0, 0) == 1);
}

TEST_CASE("race and moon: what is left of a power of 1000 for each kindred, and 150 more or less by the moon")
{
    SpellWorld w;
    struct {
        int kindred, power;
    } rows[] = {{KIN_ARCHHARAKIM, 1050}, {KIN_ARCHTEMPLAR, 950},
                {KIN_SORCERER, 1100},    {KIN_WARRIOR, 1100},
                {KIN_SEYAN_DU, 950},     {KIN_HARAKIM, 1000},
                {KIN_MERCENARY, 1050},   {KIN_TEMPLAR, 900},
                {KIN_MONSTER, 1000},     {0, 1000}};

    for (auto &r : rows) {
        INFO("kindred ", r.kindred);
        globals()->newmoon = globals()->fullmoon = 0;
        CHECK(spell_race_mod(1000, r.kindred | KIN_MALE) == r.power);
        CHECK(spell_race_mod(1000, r.kindred | KIN_FEMALE | KIN_PURPLE) == r.power);
        globals()->newmoon = 1;
        CHECK(abs(spell_race_mod(1000, r.kindred) - (r.power - 150)) <= 1); /* (a double, rounded down) */
        globals()->newmoon = 0;
        globals()->fullmoon = 1;
        CHECK(abs(spell_race_mod(1000, r.kindred) - (r.power + 150)) <= 1);
    }
}

TEST_CASE("mana: Concentrate takes off a third of the cost for each 100 of it, if the skill is known")
{
    SpellWorld w;
    Mage mage;
    auto paid = [&](int cost) {
        mage.rest();
        CHECK(spellcost(mage.c, cost) == 0);
        return mage.mana_spent();
    };

    CHECK(paid(30) == 30);
    mage.c->skill[SK_CONCEN][ST_TOTAL] = 100;
    CHECK(paid(30) == 30);
    mage.c->skill[SK_CONCEN][ST_BARE] = 1;
    CHECK(paid(30) == 20);
    CHECK(paid(35) == 24);
    mage.c->skill[SK_CONCEN][ST_TOTAL] = 255; /* the most a skill can be: 85 of 100 */
    CHECK(paid(100) == 15);

    mage.c->a_mana = 15 * 1000 - 1; /* the lower cost is what he must have */
    CHECK(spellcost(mage.c, 100) == -1);
    CHECK(mage.hear().text == "You don't have enough mana.\n");
    CHECK(mage.c->a_mana == 15 * 1000 - 1);
    mage.c->a_mana = 15 * 1000;
    CHECK(spellcost(mage.c, 100) == 0);
    CHECK(mage.c->a_mana == 0);
}

TEST_CASE("exhaustion: a spell of the strongest power that hinders the next cast")
{
    SpellWorld w;
    Mage mage;

    CHECK(is_exhausted(mage.c) == 0);
    CHECK(mage.hear().text.empty());
    add_exhaust(mage.c, 50);
    Item it = spell_on(mage.c, SK_BLAST);
    REQUIRE(it);
    CHECK(std::string(it->name) == "Spell Exhaustion");
    CHECK(it.has(IF_SPELL));
    CHECK(it->sprite[1] == 97);
    CHECK(it->duration == 50);
    CHECK(it->active == 50);
    CHECK(it->power == 255);
    CHECK(is_exhausted(mage.c) == 1);
    CHECK(mage.hear().text == "You are still exhausted from your last spell!\n");

    end_spells(mage.c);
    world.item_templates[IT_BLANK].used = USE_EMPTY;
    capture_stderr([&] { add_exhaust(mage.c, 50); });
    CHECK(spell_count(mage.c) == 0);
}

TEST_CASE("the strength a buff may have is the sum of the bare attributes")
{
    SpellWorld w;
    Mage mage;

    for (int n = 0; n < MAXATTRIB; n++) {
        mage.c->attrib[n][ST_BARE] = (unsigned char)(1 << (n + 3));
        mage.c->attrib[n][ST_TOTAL] = 200;
    }
    CHECK(spellpower(mage.c) == 8 + 16 + 32 + 64 + 128);
}

/* ---- the spells on a character ---- */

namespace {

/* a spell that is on nobody yet */
Item loose_spell(int temp, int power, int active = minutes(10))
{
    Item it = Item::create(IT_BLANK);

    REQUIRE(it);
    it->flags |= IF_SPELL;
    it->temp = (unsigned short)temp;
    it->power = (unsigned)power;
    it->duration = it->active = (unsigned)active;
    return it;
}

} // namespace

TEST_CASE("adding a spell: one of the same kind is replaced, unless it is stronger and lasts more than a minute")
{
    SpellWorld w;
    Character c = plain_player("Mage");
    struct {
        int old_power, old_active, power;
        bool replaced;
    } rows[] = {{50, minutes(10), 60, true},
                {50, minutes(10), 50, true},
                {50, minutes(10), 49, false},
                {50, minutes(1) + 1, 49, false},
                {50, minutes(1), 49, true}};

    for (auto &r : rows) {
        INFO("power ", r.power, " over ", r.old_power, " with ", r.old_active, " left");
        end_spells(c);
        put_spell(c, SK_LIGHT);
        Item old = put_spell(c, SK_BLESS, r.old_power, r.old_active);
        Item it = loose_spell(SK_BLESS, r.power);
        c->flags &= ~CF_UPDATE;

        CHECK(c.add_spell(it) == (r.replaced ? 1 : 0));
        CHECK(c->spell[1] == (unsigned)(r.replaced ? it : old).nr());
        CHECK(spell_count(c) == 2);
        CHECK((old->used == USE_EMPTY) == r.replaced);
        CHECK((it->used == USE_EMPTY) == !r.replaced);
        CHECK(c.has(CF_UPDATE) == r.replaced);
        if (r.replaced) {
            CHECK(it->carried == c.nr());
        }
    }
}

TEST_CASE("adding a spell: it takes the first free slot; with all 20 taken the weakest gives way to a stronger one")
{
    SpellWorld w;
    Character c = plain_player("Mage");

    fill_spells(c, 100);
    c->spell[7] = 0;
    c->spell[9] = 0;
    Item it = loose_spell(SK_BLESS, 1);
    CHECK(c.add_spell(it) == 1);
    CHECK(c->spell[7] == (unsigned)it.nr());

    fill_spells(c, 100);
    Item weakest((int)c->spell[12]), as_weak((int)c->spell[13]);
    weakest->power = as_weak->power = 40;
    it = loose_spell(SK_BLESS, 40);
    CHECK(c.add_spell(it) == 0); /* as weak as they are: not strong enough */
    CHECK(it->used == USE_EMPTY);
    CHECK(c->spell[12] == (unsigned)weakest.nr());

    it = loose_spell(SK_BLESS, 41);
    CHECK(c.add_spell(it) == 1);
    CHECK(c->spell[12] == (unsigned)it.nr()); /* the first of the two */
    CHECK(weakest->used == USE_EMPTY);
    CHECK(as_weak->used == USE_ACTIVE);
}

TEST_CASE("adding a spell: 20 spells of a power of 999 or more give way to nothing (a quirk)")
{
    SpellWorld w;
    Character c = plain_player("Mage");

    fill_spells(c, 999);
    CHECK(c.add_spell(loose_spell(SK_BLESS, 2000)) == 0);
    fill_spells(c, 998);
    CHECK(c.add_spell(loose_spell(SK_BLESS, 2000)) == 1);
}

TEST_CASE("the spell an item gives: twenty stronger spells keep it off, and the wearer hears of it")
{
    SpellWorld w;
    Mage mage;
    Item ring = carry_item(mage.c, Carried::pack, 0, {.name = "Ring"});

    ring->power = 100;
    ring->duration = 500;
    ring->attrib[AT_BRAVE][IB_ACTIVE] = 4;
    ring->attrib[AT_STREN][IB_ACTIVE] = 5;
    ring->skill[SK_HAND][IB_ACTIVE] = 6;
    ring->skill[MAXSKILL - 1][IB_ACTIVE] = 7;
    fill_spells(mage.c, 200);
    mage.c.spell_from_item(ring);
    CHECK(mage.hear().text == "Magical interference neutralised the Ring's effect.\n");
    CHECK_FALSE(spell_on(mage.c, SK_ITEMSPELL));

    fill_spells(mage.c, 50);
    mage.c.spell_from_item(ring);
    CHECK(mage.hear().text == "You feel changed.\n");
    Item given = spell_on(mage.c, SK_ITEMSPELL);
    REQUIRE(given);
    CHECK(given->active == 500);
    CHECK(given->sprite[1] == 93);
    CHECK(given->attrib[AT_BRAVE][IB_ACTIVE] == 4);
    CHECK(given->attrib[AT_STREN][IB_ACTIVE] == 5);
    CHECK(given->skill[SK_HAND][IB_ACTIVE] == 6);
    CHECK(given->skill[MAXSKILL - 1][IB_ACTIVE] == 7);
}

TEST_CASE("skills: looking one up by name takes a beginning of its first word or a number")
{
    auto lookup = [](const char *text) {
        char buf[40];

        snprintf(buf, sizeof(buf), "%s", text);
        return skill_lookup(buf);
    };

    CHECK(lookup("") == -1);
    CHECK(lookup("0") == 0);
    CHECK(lookup("1") == 1);
    CHECK(lookup("5") == 5);
    CHECK(lookup("21") == 21);
    CHECK(lookup("hand") == SK_HAND);
    CHECK(lookup("-1") == -1);
    CHECK(lookup("5000") == -1);
    CHECK(lookup("bless") == SK_BLESS);
    CHECK(lookup("BLE") == SK_BLESS);
    CHECK(lookup("xyzzy") == -1); /* not one of the numbers without a skill, whose name is empty */
    CHECK(lookup("Swrod") == -1);
}

/* ---- repair ---- */

namespace {

/* a damaged item in the mage's hand, made from a template of its own that has 3 armor; it wears down a step with
   every 1000000 of damage */
constexpr int HELMET_TEMPLATE = MAXTITEM - 5;

Item damaged_helmet(Mage &mage, int power, int state = 1)
{
    define_item_template(HELMET_TEMPLATE, {.name = "helmet"});
    world.item_templates[HELMET_TEMPLATE].armor[0] = 3;
    world.item_templates[HELMET_TEMPLATE].max_damage = 1000;
    world.item_templates[HELMET_TEMPLATE].power = (unsigned)power;
    Item it = Item::create(HELMET_TEMPLATE);
    REQUIRE(it);
    it->damage_state = (unsigned char)state;
    it->armor[0] = 1;
    it->carried = (unsigned short)mage.c.nr();
    mage.c->citem = (unsigned)it.nr();
    mage.rest();
    mage.hear();
    return it;
}

} // namespace

TEST_CASE("repair: a success leaves the item as new in the hand, for as much endurance as the item has power")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_REPAIR, 100);
    damaged_helmet(mage, 60, 3);
    Heard h;
    const std::string log = logged([&] { h = mage.cast(SK_REPAIR); });

    CHECK(h.text == "Success!\n");
    Item fresh = mage.c.hand().item();
    REQUIRE(fresh);
    CHECK(fresh->temp == HELMET_TEMPLATE);
    CHECK(fresh->damage_state == 0);
    CHECK(fresh->armor[0] == 3);
    CHECK(fresh->carried == mage.c.nr());
    int helmets = 0;
    for (Item other : Item::all()) {
        helmets += other->temp == HELMET_TEMPLATE;
    }
    CHECK(helmets == 1); /* the damaged one is gone */
    CHECK(mage.end_spent() == 60);
    CHECK(mage.mana_spent() == 0);
    CHECK(log.find("Cast Repair") != std::string::npos);
}

TEST_CASE("repair: the chance is 15 times the skill over the item's power, 18 at most, and 18 for an item without")
{
    SpellWorld w;
    Mage mage;
    auto works = [&](int power, int roll) {
        damaged_helmet(mage, power);
        return mage.cast(SK_REPAIR, {}, roll).has("Success!");
    };

    set_skill(mage.c, SK_REPAIR, 100);
    CHECK(works(100, 15));
    CHECK_FALSE(works(100, 16));
    CHECK(works(90, 16));
    CHECK_FALSE(works(90, 17));
    CHECK(works(20, 18));
    CHECK_FALSE(works(20, 19));
    CHECK(works(0, 18));
    CHECK_FALSE(works(0, 19));
}

TEST_CASE("repair: a failure damages the item a step further, two if the roll missed by more than three")
{
    /* (three steps for a miss by more than six: never, a skill as high as the item's power fails by four at most) */
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_REPAIR, 100);
    Item it = damaged_helmet(mage, 100);
    CHECK(mage.cast(SK_REPAIR, {}, 18).text == "You failed.\nThe helmet you are using was slightly damaged.\n");
    CHECK(it->damage_state == 2);
    CHECK(mage.c.hand().item() == it);
    CHECK(mage.end_spent() == 100);

    it = damaged_helmet(mage, 100);
    it->armor[0] = it->armor[1] = 3; /* damaged, it protects less */
    CHECK(mage.cast(SK_REPAIR, {}, 19).text ==
          "You failed.\nThe helmet you are using was slightly damaged.\nThe helmet you are using was damaged.\n");
    CHECK(it->damage_state == 3);
    CHECK(it->armor[0] == 1);
    CHECK(it->armor[1] == 1);

    it = damaged_helmet(mage, 0, 4); /* and the last step destroys it */
    CHECK(mage.cast(SK_REPAIR, {}, 19).text == "You failed.\nThe helmet you were using was destroyed.\n");
    CHECK(it->used == USE_EMPTY);
    CHECK(mage.c.hand().empty());
}

TEST_CASE("repair: nothing in the hand, money or a build marker, a whole item, one too hard or beyond repair")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_REPAIR, 100);
    /* the hand holds 0x80000000 | amount for money, and 0x40000000 / 0x20000000 markers in build mode */
    for (unsigned hand : {0u, 0x80000000u | 500, 0x80000000u, 0x40000000u | 1, 0x20000000u | 16430}) {
        INFO("hand ", hand);
        mage.c->citem = hand;
        CHECK(mage.cast(SK_REPAIR).text == "Repair. Repair what?\n");
        CHECK(mage.c->citem == hand);
    }
    Item it = damaged_helmet(mage, 60, 0);
    CHECK(mage.cast(SK_REPAIR).text == "That isn't damaged.\n");
    it = damaged_helmet(mage, 101);
    CHECK(mage.cast(SK_REPAIR).text == "That's too difficult for you.\n");
    it = damaged_helmet(mage, 60);
    it->flags |= IF_NOREPAIR;
    CHECK(mage.cast(SK_REPAIR).text == "That's too difficult for you.\n");
    CHECK(mage.end_spent() == 0);
    CHECK(mage.c.hand().item() == it);
    CHECK(it->damage_state == 1);
}

TEST_CASE("repair: too little endurance, also below 0, stops it; exactly enough does not")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_REPAIR, 100);
    Item it = damaged_helmet(mage, 60);
    for (int end : {60 * 1000 - 1, 0, -5000}) { /* hits and running can take it below 0 */
        mage.c->a_end = end;
        CHECK(mage.cast(SK_REPAIR).text == "You're too exhausted to repair that.\n");
        CHECK(mage.c->a_end == end);
        CHECK(it->damage_state == 1);
    }
    mage.c->a_end = 60 * 1000;
    CHECK(mage.cast(SK_REPAIR).text == "Success!\n");
    CHECK(mage.c->a_end == 0);
}

TEST_CASE("repair: an item whose template is gone cannot be made new, but is not damaged further")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_REPAIR, 100);
    Item it = damaged_helmet(mage, 60);
    it->temp = MAXTITEM + 5; /* no such template */
    CHECK(mage.cast(SK_REPAIR).text == "You failed.\n");
    CHECK(mage.c.hand().item() == it);
    CHECK(it->damage_state == 1);
}

/* ---- warcry ---- */

namespace {

/* a warcrier with a cry of 100, who hears what comes of it */
struct Warcrier : Mage {
    Warcrier()
    {
        set_skill(c, SK_WARCRY, 100);
    }
    /* "affected of in range" */
    std::string cry()
    {
        rest();
        const std::string text = cast(SK_WARCRY).text, before = "You cry out loud and clear. You affected ",
                          after = " creatures in range.\n";
        const size_t at = text.find(before);
        REQUIRE(at == 0); /* nothing else is said */
        const std::string rest = text.substr(at + before.size());
        REQUIRE(rest.size() > after.size());
        CHECK(rest.substr(rest.size() - after.size()) == after);
        return rest.substr(0, rest.size() - after.size());
    }
};

} // namespace

TEST_CASE("warcry: stuns those around for three seconds and frightens them for a minute")
{
    SpellWorld w;
    Warcrier crier;
    Witness foe(plain_npc("Foe", ARENA_X + 2), MAXPLAYER - 2);

    std::string counted;
    const std::string log = logged([&] { counted = crier.cry(); });
    CHECK(counted == "1 of 1");
    CHECK(foe.hear().text == "You hear Mage's warcry. You feel frightened and immobilized.\n");
    Item stun = spell_on(foe.c, SK_WARCRY_STUN), fear = spell_on(foe.c, SK_WARCRY_FEAR);

    REQUIRE(stun);
    CHECK(std::string(stun->name) == "Warcry Stun");
    CHECK(stun.has(IF_SPELL));
    CHECK(stun->sprite[1] == 91);
    CHECK(stun->duration == (unsigned)seconds(3));
    CHECK(stun->active == (unsigned)seconds(3));
    CHECK(stun->power == 100);
    REQUIRE(fear);
    CHECK(std::string(fear->name) == "Warcry Fear");
    CHECK(fear.has(IF_SPELL));
    CHECK(fear->sprite[1] == 89);
    CHECK(fear->duration == (unsigned)minutes(1));
    CHECK(fear->active == (unsigned)minutes(1));
    CHECK(fear->power == 50);
    for (int n = 0; n < MAXATTRIB; n++) {
        CHECK(fear->attrib[n][IB_ACTIVE] == -15);
    }
    CHECK(is_enemy(foe.c, crier.c));
    CHECK(crier.end_spent() == 150);
    CHECK(crier.mana_spent() == 0);
    CHECK(exhausted_for(crier.c) == 0);
    CHECK(pictures(foe.c) == Ints{SPELL_VISUAL_WARCRY_HIT});
    CHECK(pictures(crier.c) == Ints{SPELL_VISUAL_WARCRY});
    CHECK(glows(foe.c) == std::set<int>{FX_EVILMAGIC});
    CHECK(glows(crier.c).empty());
    CHECK(log.find("Cast Warcry on Foe") != std::string::npos);
}

TEST_CASE("warcry: it takes 150 endurance")
{
    SpellWorld w;
    Warcrier crier;
    Character foe = plain_npc("Foe", ARENA_X + 2);

    crier.c->a_end = 150 * 1000 - 1;
    CHECK(crier.cast(SK_WARCRY).text == "You're too exhausted!\n");
    CHECK(crier.c->a_end == 150 * 1000 - 1);
    CHECK(spell_count(foe) == 0);
    CHECK(pictures(crier.c).empty());
    crier.c->a_end = 150 * 1000;
    CHECK(crier.cast(SK_WARCRY).has("You affected 1 of 1 creatures in range."));
    CHECK(crier.c->a_end == 0);
}

TEST_CASE("warcry: it reaches 10 tiles in every direction, not 11, and doesn't count the warcrier")
{
    SpellWorld w;
    Warcrier crier;
    const int offsets[][2] = {{10, 0},   {-10, 0},  {0, 10}, {0, -10}, {10, 10}, {-10, -10},
                              {10, -10}, {-10, 10}, {11, 0}, {-11, 0}, {0, 11},  {0, -11}};
    std::vector<Character> around;

    for (auto &o : offsets) {
        around.push_back(plain_npc("Creature", ARENA_X + o[0], ARENA_Y + o[1]));
    }
    CHECK(crier.cry() == "8 of 8");
    CHECK(spell_count(crier.c) == 0);
    for (size_t n = 0; n < around.size(); n++) {
        INFO("offset ", offsets[n][0], ",", offsets[n][1]);
        const bool in_range = abs(offsets[n][0]) <= 10 && abs(offsets[n][1]) <= 10;
        CHECK((bool)spell_on(around[n], SK_WARCRY_STUN) == in_range);
        CHECK((bool)spell_on(around[n], SK_WARCRY_FEAR) == in_range);
    }
}

TEST_CASE("warcry: at the map's edge it reaches the last row and column inside it")
{
    SpellWorld w;
    Warcrier crier;
    Character target = plain_npc("Target", ARENA_X + 2);
    /* the warcrier, and the target on the map's first or last row or column inside the edge */
    const int spots[][4] = {
            {5, 300, 1, 300}, {MAPX - 6, 300, MAPX - 2, 300}, {300, 5, 300, 1}, {300, MAPY - 6, 300, MAPY - 2}};

    for (auto &s : spots) {
        INFO("warcrier ", s[0], ",", s[1], " target ", s[2], ",", s[3]);
        game().map.remove(crier.c);
        game().map.remove(target);
        REQUIRE(crier.c.place_at(s[0], s[1]));
        REQUIRE(target.place_at(s[2], s[3]));
        end_spells(target);
        CHECK(crier.cry() == "1 of 1");
        CHECK(spell_on(target, SK_WARCRY_STUN));
    }
}

TEST_CASE("warcry: the good unless fought, those one may not attack, the resistant, the group and the immortal only "
          "hear it")
{
    SpellWorld w;
    Warcrier crier;
    Character c = crier.c;
    Witness foe(plain_npc("Foe", ARENA_X + 2), MAXPLAYER - 2);
    auto frightened = [&] {
        end_spells(foe.c);
        foe.hear();
        const std::string counted = crier.cry(), heard = foe.hear().text;
        const bool yes = (bool)spell_on(foe.c, SK_WARCRY_STUN);
        CHECK(counted == (yes ? "1 of 1" : "0 of 1"));
        CHECK(heard ==
              (yes ? "You hear Mage's warcry. You feel frightened and immobilized.\n" : "You hear Mage's warcry.\n"));
        return yes;
    };

    CHECK(frightened());

    foe.c->npc_state.god_call_time =
            globals()->ticker + 1; /* (the good call their god for help, but not at once again) */
    foe.c->alignment = 10000;
    CHECK_FALSE(frightened());
    c->attack_cn = (unsigned short)foe.c.nr();
    CHECK(frightened());
    c->attack_cn = 0;
    foe.c->alignment = 9999;
    CHECK(frightened());

    foe.c->skill[SK_RESIST][ST_TOTAL] = 101;
    CHECK_FALSE(frightened());
    foe.c->skill[SK_RESIST][ST_TOTAL] = 100;
    CHECK(frightened());

    c->player.group_members[0] = foe.c.nr();
    CHECK_FALSE(frightened());
    c->player.group_members[0] = 0;
    c->player.group_members[GROUP_MEMBERS - 1] = foe.c.nr();
    CHECK_FALSE(frightened());
    c->player.group_members[GROUP_MEMBERS - 1] = 0;

    foe.c->flags |= CF_IMMORTAL;
    CHECK_FALSE(frightened());
    foe.c->flags &= ~CF_IMMORTAL;

    Tile::at(foe.c->x, foe.c->y)->flags |= MF_NOFIGHT;
    CHECK_FALSE(frightened());
    Tile::at(foe.c->x, foe.c->y)->flags &= ~MF_NOFIGHT;

    forget_enemies(foe.c);
    foe.c->flags |= CF_SPELLIGNORE; /* he is frightened, but does not turn on the warcrier */
    CHECK(frightened());
    CHECK_FALSE(is_enemy(foe.c, c));
}

TEST_CASE("warcry: a purple player's attack on another is remembered, one he may not frighten is not")
{
    SpellWorld w;
    Warcrier crier;
    Character victim = plain_player("Victim", ARENA_X + 2);

    globals()->ticker = 5000;
    crier.c->kindred |= KIN_PURPLE;
    CHECK(crier.cry() == "0 of 1");
    CHECK(crier.c->player.attack_time == 0);
    victim->kindred |= KIN_PURPLE;
    CHECK(crier.cry() == "1 of 1");
    CHECK(crier.c->player.attack_time == 5000);
    CHECK(crier.c->player.attack_victim == victim.nr());
}

TEST_CASE("warcry: without a template for spell items nobody is frightened")
{
    SpellWorld w;
    Warcrier crier;
    Character foe = plain_npc("Foe", ARENA_X + 2);

    world.item_templates[IT_BLANK].used = USE_EMPTY;
    capture_stderr([&] { CHECK(crier.cry() == "0 of 1"); });
    CHECK(spell_count(foe) == 0);
}

/* ---- where magic does not work ---- */

TEST_CASE("a no-magic place takes no spell, unless one wears the sun amulet; what is no magic (a burn, exhaustion) "
          "works there")
{
    BlankWorld w;
    Character c = make_player({.name = "Ann"});
    const auto thing = [] {
        return Item::create(IT_BLANK);
    };

    define_item_template(IT_BLANK, {.name = "spell", .flags = IF_SPELL});
    Tile::at(ARENA_X, ARENA_Y)->flags = MF_NOMAGIC;
    c.recompute();
    REQUIRE(c.has(CF_NOMAGIC));
    Item spell = thing();
    CHECK(c.add_spell(spell) == 0);
    CHECK(spell->used == USE_EMPTY);
    CHECK(c->spell[0] == 0u);

    Item burn = thing();
    CHECK(c.add_effect(burn) == 1);
    CHECK(c->spell[0] == (unsigned)burn.nr());

    c->spell[0] = 0;
    carry_item(c, Carried::worn, WN_NECK)->temp = IT_SUN_AMULET;
    c.recompute();
    REQUIRE_FALSE(c.has(CF_NOMAGIC));
    CHECK(c.add_spell(thing()) == 1);
}
