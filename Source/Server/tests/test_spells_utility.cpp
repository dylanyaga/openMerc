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
 * The spells that are one of a kind (game/skills/spells.cpp): identify, recall, dispel magic, guardian angel and ghost
 * companion, each by what it costs, what it does and what everyone is told, on a blank world.
 */
#include "testutil.h"

#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"

#include "spellcaster.h"

namespace {

using Ints = std::vector<int>;
using Glows = std::set<int>;

/* a caster and someone two tiles to the right of him who hears too, both with references of their own */
struct Two {
    Mage mage;
    Witness other;
    Character c, co;

    explicit Two(Character who) : other(who, MAXPLAYER - 2), c(mage.c), co(who)
    {
        copy_text(c->reference, "the mage");
        copy_text(co->reference, "the other");
        c->sound = 64;
        co->sound = 128;
        again();
    }
    void again()
    {
        end_spells(c);
        end_spells(co);
        clear_effects();
        forget_enemies(co);
        mage.rest();
        mage.hear();
        other.hear();
    }
};

Character other_player()
{
    return plain_player("Other", ARENA_X + 2);
}
Character other_npc()
{
    return plain_npc("Other", ARENA_X + 2);
}

/* the checks every spell of this file but guardian angel makes before it costs anything */
void check_exhaustion_and_mana(Mage &mage, int nr, int mana)
{
    end_spells(mage.c);
    mage.rest();
    add_exhaust(mage.c, 100);
    CHECK(mage.cast(nr).text == "You are still exhausted from your last spell!\n");
    CHECK(mage.mana_spent() == 0);

    end_spells(mage.c);
    put_spell(mage.c, SK_LIGHT); /* (something for a dispel to take off) */
    mage.c->a_mana = mana * 1000 - 1;
    CHECK(mage.cast(nr).text == "You don't have enough mana.\n");
    CHECK(mage.c->a_mana == mana * 1000 - 1);
    CHECK(exhausted_for(mage.c) == 0);
    end_spells(mage.c);
    mage.rest();
    mage.hear();
}

} // namespace

TEST_CASE("one-off spells: cast by themselves, without a use, they do nothing")
{
    SpellWorld w;
    Mage mage;

    for (int nr : {SK_IDENT, SK_RECALL, SK_DISPEL, SK_WIMPY, SK_GHOST}) {
        INFO("spell ", nr);
        CHECK(spell(nr)->cast(mage.c, mage.c, 100) == 0);
        CHECK(spell_count(mage.c) == 0);
    }
}

/* ---- identify ---- */

TEST_CASE("identify: the item in the hand is described, every value it changes on a line, and marked as identified")
{
    SpellWorld w;
    Mage mage;
    Item it = carry_item(mage.c, Carried::hand, 0, {.name = "Magic Sword"});

    set_skill(mage.c, SK_IDENT, 100);
    mage.c->sound = 64;
    it->attrib[AT_WILL][IB_WORN] = 3;
    it->attrib[AT_AGIL][IB_ACTIVE] = -4;
    it->attrib[AT_STREN][IB_REQUIRED] = 20;
    it->hp[IB_WORN] = 10;
    it->hp[IB_ACTIVE] = -5;
    it->hp[IB_REQUIRED] = 50;
    it->end[IB_WORN] = 11;
    it->end[IB_ACTIVE] = -6;
    it->end[IB_REQUIRED] = 51;
    it->mana[IB_WORN] = 12;
    it->mana[IB_ACTIVE] = -7;
    it->mana[IB_REQUIRED] = 52;
    it->skill[SK_SWORD][IB_WORN] = 7;
    it->skill[SK_SWORD][IB_ACTIVE] = 8;
    it->skill[SK_SWORD][IB_REQUIRED] = 30;
    it->weapon[0] = 5;
    it->weapon[1] = 6;
    it->armor[0] = -1;
    it->armor[1] = 2;
    it->light[0] = 100;
    it->light[1] = 120;
    it->power = 60;
    it->min_rank = 5;

    const std::string wanted = "Magic Sword:\n"
                               "Stat         Mod0 Mod1 Min\n"
                               "Willpower      +3   +0   0\n"
                               "Agility        +0   -4   0\n"
                               "Strength       +0   +0  20\n"
                               "Hitpoints     +10   -5  50\n"
                               "Endurance     +11   -6  51\n"
                               "Mana          +12   -7  52\n"
                               "Sword          +7   +8  30\n"
                               "Weapon         +5   +6\n"
                               "Armor          -1   +2\n"
                               "Light        +100 +120\n"
                               "Power         +60\n"
                               "Min. Rank      +5\n";
    Heard h;
    const std::string log = logged([&] { h = mage.cast(SK_IDENT); });

    CHECK(h.text == wanted);
    CHECK(h.sounds == Ints{64 + SND_CAST});
    CHECK(it.has(IF_IDENTIFIED));
    CHECK(mage.mana_spent() == 25);
    CHECK(exhausted_for(mage.c) == seconds(2));
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_IDENTIFY});
    CHECK(glows(mage.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Identify") != std::string::npos);

    /* again: the mark goes */
    end_spells(mage.c);
    CHECK(mage.cast(SK_IDENT).text == wanted + "Identify data removed from item.\n");
    CHECK_FALSE(it.has(IF_IDENTIFIED));
}

TEST_CASE("identify: a value is shown if it is changed worn, changed when active, or required; a plain item shows none")
{
    SpellWorld w;
    Mage mage;
    auto lines = [&](void (*change)(Item it)) {
        Item it = carry_item(mage.c, Carried::hand, 0, {.name = "Thing"});

        change(it);
        it.identify_to(mage.c, 0);
        const std::string text = mage.hear().text, head = "Thing:\nStat         Mod0 Mod1 Min\n";
        CHECK(text.substr(0, head.size()) == head);
        return text.substr(head.size());
    };

    CHECK(lines([](Item) {}).empty());
    CHECK(lines([](Item it) { it->attrib[AT_BRAVE][IB_WORN] = 1; }) == "Braveness      +1   +0   0\n");
    CHECK(lines([](Item it) { it->skill[SK_HAND][IB_WORN] = 1; }) == "Hand to Hand   +1   +0   0\n");
    CHECK(lines([](Item it) { it->hp[IB_WORN] = 1; }) == "Hitpoints      +1   +0   0\n");
    CHECK(lines([](Item it) { it->hp[IB_ACTIVE] = 1; }) == "Hitpoints      +0   +1   0\n");
    CHECK(lines([](Item it) { it->hp[IB_REQUIRED] = 1; }) == "Hitpoints      +0   +0   1\n");
    CHECK(lines([](Item it) { it->end[IB_WORN] = 1; }) == "Endurance      +1   +0   0\n");
    CHECK(lines([](Item it) { it->end[IB_ACTIVE] = 1; }) == "Endurance      +0   +1   0\n");
    CHECK(lines([](Item it) { it->end[IB_REQUIRED] = 1; }) == "Endurance      +0   +0   1\n");
    CHECK(lines([](Item it) { it->mana[IB_WORN] = 1; }) == "Mana           +1   +0   0\n");
    CHECK(lines([](Item it) { it->mana[IB_ACTIVE] = 1; }) == "Mana           +0   +1   0\n");
    CHECK(lines([](Item it) { it->mana[IB_REQUIRED] = 1; }) == "Mana           +0   +0   1\n");
    CHECK(lines([](Item it) { it->skill[SK_AXE][IB_WORN] = 1; }) == "Axe            +1   +0   0\n");
    CHECK(lines([](Item it) { it->skill[SK_AXE][IB_ACTIVE] = 1; }) == "Axe            +0   +1   0\n");
    CHECK(lines([](Item it) { it->skill[SK_AXE][IB_REQUIRED] = 1; }) == "Axe            +0   +0   1\n");
    CHECK(lines([](Item it) { it->weapon[0] = 1; }) == "Weapon         +1   +0\n");
    CHECK(lines([](Item it) { it->weapon[1] = 1; }) == "Weapon         +0   +1\n");
    CHECK(lines([](Item it) { it->armor[0] = 1; }) == "Armor          +1   +0\n");
    CHECK(lines([](Item it) { it->armor[1] = 1; }) == "Armor          +0   +1\n");
    CHECK(lines([](Item it) { it->light[0] = 1; }) == "Light          +1   +0\n");
    CHECK(lines([](Item it) { it->light[1] = 1; }) == "Light          +0   +1\n");
}

TEST_CASE("identify: with an empty hand the chosen target is described, spells, skills by pairs, and attributes")
{
    SpellWorld w;
    Two t(other_player());

    set_skill(t.c, SK_IDENT, 100);
    put_spell(t.co, SK_BLESS, 40, minutes(3) + seconds(7), "Bless");
    set_skill(t.co, SK_HAND, 20);
    t.co->skill[SK_HAND][ST_TOTAL] = 30;
    set_skill(t.co, SK_SWORD, 21);
    set_skill(t.co, SK_AXE, 22);
    t.co->attrib[AT_WILL][ST_TOTAL] = 61;

    Heard h = t.mage.cast(SK_IDENT, t.co);
    CHECK(h.text == "Other:\n \n"
                    "Bless for 3m 7s power of 40\n \n"
                    "Hand to Hand  20/ 30  !  Sword         21/ 21\n"
                    "Axe           22/ 22\n"
                    "Braveness     50/ 50  !  Willpower     50/ 61\n"
                    "Intuition     50/ 50  !  Agility       50/ 50\n"
                    "Strength      50/ 50\n \n");
    CHECK(t.other.hear().text.empty());
    CHECK(pictures(t.co) == Ints{SPELL_VISUAL_IDENTIFY});
    CHECK(pictures(t.c) == Ints{SPELL_VISUAL_IDENTIFY | SPELL_VISUAL_CASTER});
    CHECK(glows(t.co) == Glows{FX_GOODMAGIC});
    CHECK(glows(t.c) == Glows{FX_CASTERMAGIC});
}

TEST_CASE("identify: without a target, or with money in the hand, the caster sees himself")
{
    SpellWorld w;
    Mage mage;
    const std::string self = "Mage:\n \nNo spells active.\n \n"
                             "Identify     100/100\n"
                             "Braveness     50/ 50  !  Willpower     50/ 50\n"
                             "Intuition     50/ 50  !  Agility       50/ 50\n"
                             "Strength      50/ 50\n \n";

    set_skill(mage.c, SK_IDENT, 100);
    CHECK(mage.cast(SK_IDENT).text == self);
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_IDENTIFY});
    CHECK(glows(mage.c) == Glows{FX_GOODMAGIC, FX_CASTERMAGIC});

    end_spells(mage.c);
    mage.c->citem = 0x80000000u | 500;
    CHECK(mage.cast(SK_IDENT).text == self);
    CHECK(mage.c->citem == (0x80000000u | 500));

    /* two skills share a line, and no line is left over */
    end_spells(mage.c);
    mage.c->citem = 0;
    set_skill(mage.c, SK_RECALL, 5);
    CHECK(mage.cast(SK_IDENT).has("active.\n \nRecall         5/  5  !  Identify     100/100\nBraveness"));
}

TEST_CASE("identify: the focus roll is 18 times the skill over the item's power, the target's Resist, or 10 for "
          "oneself; a lost focus costs the mana only")
{
    SpellWorld w;
    Two t(other_player());

    set_skill(t.c, SK_IDENT, 100);
    auto holds = [&](Character target, int roll) {
        t.again();
        const bool held = !t.mage.cast(SK_IDENT, target, roll).has("You lost your focus!\n");
        CHECK(t.mage.mana_spent() == 25);
        CHECK((exhausted_for(t.c) != 0) == held);
        return held;
    };

    t.co->skill[SK_RESIST][ST_TOTAL] = 120;
    CHECK(holds(t.co, 15));
    CHECK_FALSE(holds(t.co, 16));

    set_skill(t.c, SK_IDENT, 7);
    CHECK(holds({}, 12));
    CHECK_FALSE(holds({}, 13));

    set_skill(t.c, SK_IDENT, 100);
    Item it = carry_item(t.c, Carried::hand, 0, {.name = "Ring"});
    it->power = 150;
    CHECK(holds(t.co, 12));
    CHECK_FALSE(holds(t.co, 13));
    CHECK(it.has(IF_IDENTIFIED));
    it->power = 151; /* more than half above the skill: never */
    CHECK_FALSE(holds(t.co, 0));
}

TEST_CASE("identify: exhaustion and missing mana stop it")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_IDENT, 100);
    check_exhaustion_and_mana(mage, SK_IDENT, 25);
}

/* ---- recall ---- */

TEST_CASE("recall: a spell that will take the caster to his temple, the sooner the better he is")
{
    SpellWorld w;
    Mage mage;

    mage.c->temple_x = 123;
    mage.c->temple_y = 456;
    set_skill(mage.c, SK_RECALL, 100);
    Heard h;
    const std::string log = logged([&] { h = mage.cast(SK_RECALL); });
    Item it = spell_on(mage.c, SK_RECALL);

    REQUIRE(it);
    CHECK(h.text.empty());
    CHECK(std::string(it->name) == "Recall");
    CHECK(it.has(IF_SPELL));
    CHECK(it->sprite[1] == 90);
    CHECK(it->power == 100);
    CHECK(it->duration == 35u);
    CHECK(it->active == 35u);
    CHECK(RecallData(it).x() == 123);
    CHECK(RecallData(it).y() == 456);
    CHECK(mage.mana_spent() == 15);
    CHECK(exhausted_for(mage.c) == TICKS);
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_RECALL});
    CHECK(glows(mage.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Recall") != std::string::npos);

    for (auto [level, ticks] : {std::pair{4, 59}, {200, 10}, {204, 9}, {250, 9}}) { /* half a second at least */
        INFO("level ", level);
        end_spells(mage.c);
        set_skill(mage.c, SK_RECALL, level);
        mage.cast(SK_RECALL);
        CHECK(spell_on(mage.c, SK_RECALL)->active == (unsigned)ticks);
    }
}

TEST_CASE("recall: exhaustion, missing mana, a lost focus and stronger spells keep it from happening")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_RECALL, 100);
    check_exhaustion_and_mana(mage, SK_RECALL, 15);

    CHECK(mage.cast(SK_RECALL, {}, 18).text.empty());
    CHECK(spell_on(mage.c, SK_RECALL));
    end_spells(mage.c);
    mage.rest();
    CHECK(mage.cast(SK_RECALL, {}, BAD_ROLL).text == "You lost your focus!\n");
    CHECK(mage.mana_spent() == 15);
    CHECK(spell_count(mage.c) == 0);

    fill_spells(mage.c, 200);
    clear_effects();
    CHECK(mage.cast(SK_RECALL).text == "Magical interference neutralised the Recall's effect.\n");
    CHECK_FALSE(spell_on(mage.c, SK_RECALL));
    CHECK(exhausted_for(mage.c) == 0);
    CHECK(pictures(mage.c).empty());
}

TEST_CASE("recall and guardian angel: without a template for spell items nothing happens")
{
    SpellWorld w;
    Mage mage;

    world.item_templates[IT_BLANK].used = USE_EMPTY;
    set_skill(mage.c, SK_RECALL, 100);
    set_skill(mage.c, SK_WIMPY, 100);
    capture_stderr([&] {
        CHECK(mage.cast(SK_RECALL).text.empty());
        CHECK(mage.cast(SK_WIMPY).text.empty());
    });
    CHECK(spell_count(mage.c) == 0);
    CHECK(pictures(mage.c).empty());
}

/* ---- dispel magic ---- */

TEST_CASE("dispel: on himself the caster loses his first spell, but a curse before all others and his guardian angel "
          "never")
{
    SpellWorld w;
    Mage mage;

    mage.c->sound = 64;
    set_skill(mage.c, SK_DISPEL, 100);
    put_spell(mage.c, SK_WIMPY, 10, 100, "Guardian Angel");
    put_spell(mage.c, SK_LIGHT, 10, 100, "Light");
    put_spell(mage.c, SK_BLESS, 10, 100, "Bless");
    put_spell(mage.c, SK_CURSE, 10, 100, "Curse");
    mage.c->flags &= ~CF_UPDATE;

    Heard h;
    const std::string log = logged([&] { h = mage.cast(SK_DISPEL); });
    CHECK(h.text == "Curse has been removed.\n");
    CHECK(h.sounds == Ints{64 + SND_CAST});
    CHECK_FALSE(spell_on(mage.c, SK_CURSE));
    CHECK(mage.c.has(CF_UPDATE));
    CHECK(mage.mana_spent() == 25);
    CHECK(exhausted_for(mage.c) == seconds(2));
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_DISPEL});
    CHECK(glows(mage.c) == Glows{FX_GOODMAGIC, FX_CASTERMAGIC});
    CHECK(log.find("Cast Dispel") != std::string::npos);

    auto rested = [&] {
        Item it = spell_on(mage.c, SK_BLAST);
        for (int n = 0; n < MAXSPELL; n++) {
            if (it && mage.c->spell[n] == (unsigned)it.nr()) {
                mage.c->spell[n] = 0;
                it->used = USE_EMPTY;
            }
        }
        mage.rest();
    };
    rested();
    CHECK(mage.cast(SK_DISPEL).text == "Light has been removed.\n");
    rested();
    CHECK(mage.cast(SK_DISPEL).text == "Bless has been removed.\n");
    rested();
    CHECK(mage.cast(SK_DISPEL).text == "But you aren't spelled!\n");
    CHECK(mage.mana_spent() == 0);
    CHECK(spell_on(mage.c, SK_WIMPY));
}

TEST_CASE("dispel: a caster who chose himself is told twice")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_DISPEL, 100);
    put_spell(mage.c, SK_BLESS, 10, 100, "Bless");
    CHECK(mage.cast(SK_DISPEL, mage.c).text == "Bless has been removed.\nRemoved Bless from Mage.\n");
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_DISPEL});
}

TEST_CASE("dispel: a curse is taken off another player whatever he is, with the pictures of a good spell")
{
    SpellWorld w;
    Two t(other_player());

    set_skill(t.c, SK_DISPEL, 100);
    t.c->kindred |= KIN_PURPLE;
    t.c->player.attack_time = 0;
    globals()->ticker = 5000;
    put_spell(t.co, SK_BLESS, 10, 100, "Bless");
    put_spell(t.co, SK_CURSE, 10, 100, "Curse");
    t.co->flags &= ~CF_UPDATE;

    Heard h;
    const std::string log = logged([&] { h = t.mage.cast(SK_DISPEL, t.co); });
    CHECK(h.text == "Removed Curse from Other.\n");
    CHECK(h.sounds == Ints{64 + SND_CAST});
    Heard theirs = t.other.hear();
    CHECK(theirs.text == "Curse has been removed.\n");
    CHECK(theirs.sounds == Ints{64 + SND_CAST});
    CHECK_FALSE(spell_on(t.co, SK_CURSE));
    CHECK(spell_on(t.co, SK_BLESS));
    CHECK(t.co.has(CF_UPDATE));
    CHECK(t.c->player.attack_time == 0); /* no attack */
    CHECK(t.mage.mana_spent() == 25);
    CHECK(exhausted_for(t.c) == seconds(2));
    CHECK(pictures(t.co) == Ints{SPELL_VISUAL_DISPEL});
    CHECK(pictures(t.c) == Ints{SPELL_VISUAL_DISPEL | SPELL_VISUAL_CASTER});
    CHECK(glows(t.co) == Glows{FX_GOODMAGIC});
    CHECK(glows(t.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Dispel on Other") != std::string::npos);
}

TEST_CASE("dispel: a curse alone on a player one may not attack is taken off him")
{
    SpellWorld w;
    Two t(other_player());

    set_skill(t.c, SK_DISPEL, 100);
    put_spell(t.co, SK_CURSE, 10, 100, "Curse");
    CHECK(t.mage.cast(SK_DISPEL, t.co).text == "Removed Curse from Other.\n");
    CHECK(spell_count(t.co) == 0);
}

TEST_CASE("dispel: any other spell of another only where one may attack him, and between players it is an attack")
{
    SpellWorld w;
    Two t(other_player());

    globals()->ticker = 5000;
    set_skill(t.c, SK_DISPEL, 100);
    put_spell(t.co, SK_BLESS, 10, 100, "Bless");
    Heard h;
    const std::string log = logged([&] { h = t.mage.cast(SK_DISPEL, t.co); });
    CHECK(h.text == "You can't attack other players! You're not a follower of the Purple One.\n");
    CHECK(t.mage.mana_spent() == 0);
    CHECK(spell_on(t.co, SK_BLESS));
    CHECK(log.find("Prevented from dispelling Other") != std::string::npos);

    t.c->kindred |= KIN_PURPLE;
    t.co->kindred |= KIN_PURPLE;
    CHECK(t.mage.cast(SK_DISPEL, t.co).text == "Removed Bless from Other.\n");
    CHECK(t.c->player.attack_time == 5000);
    CHECK(t.c->player.attack_victim == t.co.nr());
}

TEST_CASE("dispel: an NPC takes offence at losing a spell, but not at losing a curse or while ignoring spells")
{
    SpellWorld w;
    Two t(other_npc());

    set_skill(t.c, SK_DISPEL, 100);
    put_spell(t.co, SK_CURSE);
    t.mage.cast(SK_DISPEL, t.co);
    CHECK_FALSE(spell_on(t.co, SK_CURSE));
    CHECK_FALSE(is_enemy(t.co, t.c));

    t.again();
    put_spell(t.co, SK_BLESS);
    t.co->flags |= CF_SPELLIGNORE;
    t.mage.cast(SK_DISPEL, t.co);
    CHECK_FALSE(spell_on(t.co, SK_BLESS));
    CHECK_FALSE(is_enemy(t.co, t.c));
    t.co->flags &= ~CF_SPELLIGNORE;

    t.again();
    put_spell(t.co, SK_BLESS);
    t.mage.cast(SK_DISPEL, t.co);
    CHECK(is_enemy(t.co, t.c));
}

TEST_CASE("dispel: taking a good spell off another shows the pictures of a harmful spell, taking a harmful one off "
          "those of a good one")
{
    SpellWorld w;
    Two t(other_npc());

    set_skill(t.c, SK_DISPEL, 100);
    for (int nr : {SK_CURSE, SK_STUN, SK_WARCRY_STUN, SK_WARCRY_FEAR, SK_BLAST}) {
        INFO("spell ", nr);
        t.again();
        put_spell(t.co, nr);
        t.mage.cast(SK_DISPEL, t.co);
        CHECK(pictures(t.co) == Ints{SPELL_VISUAL_DISPEL});
        CHECK(pictures(t.c) == Ints{SPELL_VISUAL_DISPEL | SPELL_VISUAL_CASTER});
    }
    for (int nr : {SK_BLESS, SK_LIGHT, SK_ITEMSPELL}) {
        INFO("spell ", nr);
        t.again();
        put_spell(t.co, nr);
        t.mage.cast(SK_DISPEL, t.co);
        CHECK(pictures(t.co) == Ints{SPELL_VISUAL_DISPEL_HARM});
        CHECK(pictures(t.c) == Ints{SPELL_VISUAL_DISPEL_HARM_CAST});
    }
}

TEST_CASE("dispel: another without spells, or with nothing but a guardian angel, isn't spelled")
{
    SpellWorld w;
    Two t(other_npc());

    set_skill(t.c, SK_DISPEL, 100);
    CHECK(t.mage.cast(SK_DISPEL, t.co).text == "Other isn't spelled!\n");
    put_spell(t.co, SK_WIMPY);
    CHECK(t.mage.cast(SK_DISPEL, t.co).text == "Other isn't spelled!\n");
    CHECK(t.mage.mana_spent() == 0);
    put_spell(t.co, SK_LIGHT, 10, 100, "Light");
    CHECK(t.mage.cast(SK_DISPEL, t.co).text == "Removed Light from Other.\n");
    CHECK(spell_on(t.co, SK_WIMPY));
}

TEST_CASE("dispel: a target whose Sense Magic comes within ten of the skill is told who it was")
{
    SpellWorld w;
    Two t(other_npc());

    set_skill(t.c, SK_DISPEL, 100);
    t.co->skill[SK_SENSE][ST_TOTAL] = 90;
    put_spell(t.co, SK_BLESS, 10, 100, "Bless");
    t.mage.cast(SK_DISPEL, t.co);
    CHECK(t.other.hear().text == "Bless has been removed.\n");
    t.again();
    t.co->skill[SK_SENSE][ST_TOTAL] = 91;
    put_spell(t.co, SK_BLESS, 10, 100, "Bless");
    t.mage.cast(SK_DISPEL, t.co);
    CHECK(t.other.hear().text == "the mage cast dispel magic on you.\n");
}

TEST_CASE(
        "dispel: the focus roll is 12 times the skill, changed by race and moon, over the spell's power; only a target "
        "sensing more than five above the skill notices a failure")
{
    SpellWorld w;
    Two t(other_npc());
    auto cast = [&](int power, int roll) {
        t.again();
        put_spell(t.co, SK_BLESS, power, 100, "Bless");
        Heard h = t.mage.cast(SK_DISPEL, t.co, roll);
        CHECK(t.mage.mana_spent() == 25);
        CHECK((bool)spell_on(t.co, SK_BLESS) == h.has("You lost your focus!\n"));
        CHECK((exhausted_for(t.c) == 0) == h.has("You lost your focus!\n"));
        return !h.has("You lost your focus!\n");
    };

    set_skill(t.c, SK_DISPEL, 100);
    CHECK(cast(100, 12));
    CHECK_FALSE(cast(100, 13));
    CHECK(cast(120, 10));
    CHECK_FALSE(cast(120, 11));
    t.c->kindred = KIN_SORCERER | KIN_MALE; /* 110: 13.2 */
    CHECK(cast(100, 13));
    CHECK_FALSE(cast(100, 14));
    t.c->kindred = PLAIN_KINDRED;

    t.co->skill[SK_SENSE][ST_TOTAL] = 105;
    CHECK_FALSE(cast(100, BAD_ROLL));
    CHECK(t.other.hear().text.empty());
    t.co->skill[SK_SENSE][ST_TOTAL] = 106;
    CHECK_FALSE(cast(100, BAD_ROLL));
    CHECK(t.other.hear().text == "the mage tried to cast dispel magic on you but failed.\n");
    CHECK_FALSE(is_enemy(t.co, t.c));

    /* on himself, nobody else notices */
    t.again();
    t.c->skill[SK_SENSE][ST_TOTAL] = 200;
    put_spell(t.c, SK_BLESS, 100);
    CHECK(t.mage.cast(SK_DISPEL, {}, BAD_ROLL).text == "You lost your focus!\n");
}

TEST_CASE("dispel: an unseen target, exhaustion and missing mana stop it")
{
    SpellWorld w;
    Two t(other_npc());

    set_skill(t.c, SK_DISPEL, 100);
    put_spell(t.co, SK_BLESS);
    {
        OutOfSight away(t.co);
        CHECK(t.mage.cast(SK_DISPEL, t.co).text == "You cannot see your target.\n");
    }
    CHECK(t.mage.mana_spent() == 0);
    check_exhaustion_and_mana(t.mage, SK_DISPEL, 25);
}

/* ---- guardian angel ---- */

TEST_CASE("guardian angel: a spell of two hours that costs endurance and a little of every pool, ended by using it "
          "again")
{
    SpellWorld w;
    Mage mage;

    mage.c->sound = 64;
    set_skill(mage.c, SK_WIMPY, 100);
    Heard h;
    std::string log = logged([&] { h = mage.cast(SK_WIMPY, {}, BAD_ROLL); }); /* there is no focus to lose */
    Item it = spell_on(mage.c, SK_WIMPY);

    REQUIRE(it);
    CHECK(h.text == "Guardian Angel active!\n");
    CHECK(h.sounds == Ints{64 + SND_CAST});
    CHECK(std::string(it->name) == "Guardian Angel");
    CHECK(it.has(IF_SPELL));
    CHECK(it.has(IF_PERMSPELL));
    CHECK(it->hp[IB_WORN] == -1);
    CHECK(it->end[IB_WORN] == -1);
    CHECK(it->mana[IB_WORN] == -1);
    CHECK(it->sprite[1] == 94);
    CHECK(it->duration == (unsigned)hours(2));
    CHECK(it->active == (unsigned)hours(2));
    CHECK(it->power == 100);
    CHECK(mage.end_spent() == 20);
    CHECK(mage.mana_spent() == 0);
    CHECK(exhausted_for(mage.c) == 0);
    CHECK(pictures(mage.c) == Ints{SPELL_VISUAL_GUARDIAN});
    CHECK(glows(mage.c) == Glows{FX_GOODMAGIC, FX_CASTERMAGIC});
    CHECK(log.find("Cast Wimp") != std::string::npos);

    mage.rest();
    mage.c->flags &= ~CF_UPDATE;
    log = logged([&] { h = mage.cast(SK_WIMPY); });
    CHECK(h.text == "Guardian Angel no longer active.\n");
    CHECK_FALSE(spell_on(mage.c, SK_WIMPY));
    CHECK(it->used == USE_EMPTY);
    CHECK(mage.c.has(CF_UPDATE));
    CHECK(mage.end_spent() == 0);
    CHECK(log.find("Removed Wimp") != std::string::npos);
}

TEST_CASE("guardian angel: too little endurance or stronger spells keep it away")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_WIMPY, 100);
    mage.c->a_end = 20 * 1000 - 1;
    CHECK(mage.cast(SK_WIMPY).text == "You're too exhausted to call on your Guardian Angel.\n");
    CHECK(mage.c->a_end == 20 * 1000 - 1);
    CHECK(spell_count(mage.c) == 0);
    mage.c->a_end = 20 * 1000;
    CHECK(mage.cast(SK_WIMPY).text == "Guardian Angel active!\n");
    CHECK(mage.c->a_end == 0);

    mage.rest();
    clear_effects();
    fill_spells(mage.c, 200);
    CHECK(mage.cast(SK_WIMPY).text == "Magical interference neutralised the Guardian Angel's effect.\n");
    CHECK(pictures(mage.c).empty());
}

/* ---- ghost companion ---- */

namespace {

/* the template ghosts are made from: every attribute may reach attrib_max, one skill, hp and end their maximums */
void define_companion(int attrib_max = 200, int skill_max = 200, int hp_max = 999, int end_max = 999)
{
    define_char_template(CT_COMPANION, {.name = "Ghost", .kindred = KIN_MONSTER | KIN_MALE});
    struct character &t = world.char_templates[CT_COMPANION];

    for (int n = 0; n < MAXATTRIB; n++) {
        t.attrib[n][ST_MAX] = (unsigned char)attrib_max;
        t.attrib[n][ST_DIFFICULTY] = 3;
    }
    t.skill[SK_HAND][ST_MAX] = (unsigned char)skill_max;
    t.skill[SK_HAND][ST_DIFFICULTY] = 2;
    t.hp[ST_MAX] = (unsigned short)hp_max;
    t.end[ST_MAX] = (unsigned short)end_max;
    t.gold = 100;
    t.mana[ST_BARE] = 77;
    t.npc.talkative = 3;
}

/* a caster of this skill, and the ghost he makes */
struct Summoner {
    Two t;

    explicit Summoner(Character other, int level = 110) : t(other)
    {
        set_skill(t.c, SK_GHOST, level);
    }
    Character summon(Character target = {})
    {
        t.again();
        t.c->player.companion = 0;
        t.mage.cast(SK_GHOST, target);
        return t.c.companion();
    }
};

void banish(Character ghost)
{
    game().map.remove(ghost);
    ghost->used = USE_EMPTY;
}

} // namespace

TEST_CASE("ghost companion: a player's ghost stands by him, follows him, belongs to his group and stays for good")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    Character c = s.t.c;

    globals()->ticker = 5000;
    c->alignment = -3000;
    Heard h;
    const std::string log = logged([&] { h = s.t.mage.cast(SK_GHOST); });
    Character ghost = c.companion();

    REQUIRE(ghost);
    CHECK(ghost->temp == CT_COMPANION);
    CHECK(abs(ghost->x - c->x) + abs(ghost->y - c->y) == 1);
    CHECK(Tile::at(ghost->x, ghost->y).character() == ghost);
    CHECK(ghost->any.group == 65536 + c.nr());
    CHECK(ghost->npc_state.master == c.nr());
    CHECK(ghost->npc_state.follow_target == c.nr());
    CHECK(ghost->npc_state.no_see_master_time == 5000 + COMPANION_TIMEOUT);
    CHECK(ghost->npc_state.enemies[0] == 0);
    CHECK(ghost->attack_cn == 0);
    CHECK(ghost->npc.die_at == 0);
    CHECK(ghost->npc.death_talk == 33);
    CHECK(ghost->npc.talkative == 3);
    CHECK((ghost->kindred & KIN_MONSTER) == 0);
    CHECK((ghost->kindred & KIN_MALE) != 0);
    CHECK(ghost->gold == 0);
    CHECK(ghost->alignment == -1500);
    CHECK(ghost->alpha == 191);
    CHECK(ghost->a_hp == 999999);
    CHECK(ghost->a_end == 999999);
    CHECK(ghost->a_mana == 999999);
    CHECK(ghost->mana[ST_BARE] == 0);
    CHECK(ghost.has(CF_UPDATE));
    CHECK(std::string(ghost->npc.say_kill) == "#14#Yes! %s buys the farm!");
    CHECK(std::string(ghost->npc.say_enemy) == "#13#Yahoo! An enemy! Prepare to die, %s!");
    CHECK(std::string(ghost->npc.say_death) == "My successor will avenge me, %s!");

    CHECK(s.t.mage.mana_spent() == 45);
    CHECK(exhausted_for(c) == seconds(4));
    CHECK(pictures(ghost) == Ints{SPELL_VISUAL_GHOST});
    CHECK(pictures(c) == Ints{SPELL_VISUAL_GHOST | SPELL_VISUAL_CASTER});
    CHECK(glows(ghost) == Glows{FX_GOODMAGIC});
    CHECK(glows(c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Created " + std::string(ghost->name) + " (" + std::to_string(ghost.nr()) +
                   ") with base 40 as Ghost Companion for the mage") != std::string::npos);
}

TEST_CASE("ghost companion: its attributes, skills and pools follow the caster's skill, within the template's maximums")
{
    SpellWorld w;
    define_companion(45, 50, 180, 999);
    world.char_templates[CT_COMPANION].attrib[AT_WILL][ST_DIFFICULTY] = 2;
    world.char_templates[CT_COMPANION].attrib[AT_INT][ST_DIFFICULTY] = 0; /* counts as 1 */
    world.char_templates[CT_COMPANION].attrib[AT_BRAVE][ST_DIFFICULTY] = 20;
    world.char_templates[CT_COMPANION].skill[SK_SWORD][ST_MAX] = 200;
    world.char_templates[CT_COMPANION].skill[SK_SWORD][ST_DIFFICULTY] = 4;
    world.char_templates[CT_COMPANION].skill[SK_AXE][ST_BARE] = 9; /* no maximum: left as it is */
    Summoner s(other_npc(), 110);
    Character ghost = s.summon();

    REQUIRE(ghost);
    /* 110 * 4 / 11 = 40, times 3 over the difficulty */
    CHECK(ghost->attrib[AT_AGIL][ST_BARE] == 40);
    CHECK(ghost->attrib[AT_STREN][ST_BARE] == 40);
    CHECK(ghost->attrib[AT_WILL][ST_BARE] == 45);
    CHECK(ghost->attrib[AT_INT][ST_BARE] == 45);
    CHECK(ghost->attrib[AT_BRAVE][ST_BARE] == 10); /* never less */
    CHECK(ghost->skill[SK_HAND][ST_BARE] == 50);
    CHECK(ghost->skill[SK_SWORD][ST_BARE] == 30);
    CHECK(ghost->skill[SK_AXE][ST_BARE] == 9);
    CHECK(ghost->hp[ST_BARE] == 180);
    CHECK(ghost->end[ST_BARE] == 200);
    banish(ghost);

    /* race and moon count */
    s.t.c->kindred = KIN_SORCERER | KIN_MALE;
    ghost = s.summon();
    CHECK(ghost->attrib[AT_AGIL][ST_BARE] == 44);
    banish(ghost);

    s.t.c->kindred = PLAIN_KINDRED;
    set_skill(s.t.c, SK_GHOST, 11);
    ghost = s.summon();
    CHECK(ghost->attrib[AT_AGIL][ST_BARE] == 10);
    CHECK(ghost->hp[ST_BARE] == 50);
    CHECK(ghost->end[ST_BARE] == 50);
    CHECK(ghost->skill[SK_HAND][ST_BARE] == 6);
}

TEST_CASE("ghost companion: its experience is what its values would have cost to raise")
{
    SpellWorld w;
    define_companion(10, 3, 52, 52);
    world.char_templates[CT_COMPANION].attrib[AT_WILL][ST_MAX] = 12;
    Summoner s(other_npc(), 33);
    Character ghost = s.summon();

    REQUIRE(ghost);
    REQUIRE(ghost->attrib[AT_WILL][ST_BARE] == 12);
    REQUIRE(ghost->hp[ST_BARE] == 52);
    REQUIRE(ghost->end[ST_BARE] == 52);
    REQUIRE(ghost->skill[SK_HAND][ST_BARE] == 3);
    /* willpower 10, 11; hit points 50, 51; endurance 50, 51; the skill 1, 2 */
    CHECK(ghost->points_tot == (150 + 199) + (150 + 153) + (50 + 51) + (1 + 2));
}

TEST_CASE("ghost companion: its armor and weapon are those of the best material its agility and strength can bear")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    struct Tier {
        int value, armor, weapon;
    } tiers[] = {{10, 14, 16}, {12, 24, 20}, {16, 34, 24}, {24, 44, 36}, {40, 54, 48}, {72, 64, 60}, {90, 80, 72}};
    auto gear = [&](int agility, int strength) {
        world.char_templates[CT_COMPANION].attrib[AT_AGIL][ST_MAX] = (unsigned char)agility;
        world.char_templates[CT_COMPANION].attrib[AT_STREN][ST_MAX] = (unsigned char)strength;
        Character ghost = s.summon();
        REQUIRE(ghost);
        REQUIRE(ghost->attrib[AT_AGIL][ST_BARE] == agility);
        REQUIRE(ghost->attrib[AT_STREN][ST_BARE] == strength);
        std::pair<int, int> got{ghost->armor_bonus, ghost->weapon_bonus};
        banish(ghost);
        return got;
    };

    set_skill(s.t.c, SK_GHOST, 250); /* a base of 90 */
    for (size_t n = 0; n < std::size(tiers); n++) {
        const Tier &t = tiers[n];
        INFO("value ", t.value);
        CHECK(gear(t.value, t.value) == std::pair{t.armor, t.weapon});
        if (n) {
            const std::pair below{tiers[n - 1].armor, tiers[n - 1].weapon};
            CHECK(gear(t.value - 1, t.value) == below);
            CHECK(gear(t.value, t.value - 1) == below);
        }
    }
}

TEST_CASE("ghost companion: against a target it is his enemy from the start, and the target notices")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    Character ghost = s.summon(s.t.co);

    REQUIRE(ghost);
    CHECK(ghost->attack_cn == s.t.co.nr());
    CHECK(ghost->npc_state.enemies[0] == (s.t.co.nr() | (s.t.co.identity() << 16)));
    CHECK(is_enemy(s.t.co, s.t.c));
    CHECK(s.t.other.hear().has("Yahoo! An enemy! Prepare to die, Other!"));
    banish(ghost);

    s.t.co->flags |= CF_SPELLIGNORE;
    ghost = s.summon(s.t.co);
    REQUIRE(ghost);
    CHECK_FALSE(is_enemy(s.t.co, s.t.c));
}

TEST_CASE("ghost companion: a caster who chose himself just gets his ghost")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    Character ghost = s.summon(s.t.c);

    REQUIRE(ghost);
    CHECK(ghost->attack_cn == 0);
    CHECK(ghost->npc_state.enemies[0] == 0);
}

TEST_CASE("ghost companion: a young ghost explains itself, one from Master Sergeant on thanks its maker")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());

    set_skill(s.t.c, SK_GHOST, 60);
    Heard h = s.t.mage.cast(SK_GHOST);
    Character ghost = s.t.c.companion();
    REQUIRE(ghost);
    REQUIRE(ghost.rank() < 6);
    CHECK(h.has(
            ": \"I shall defend you and obey your commands, Mage. I will WAIT, FOLLOW , be QUIET or ATTACK for you"));
    banish(ghost);

    s.t.again();
    s.t.c->player.companion = 0;
    set_skill(s.t.c, SK_GHOST, 250);
    h = s.t.mage.cast(SK_GHOST);
    ghost = s.t.c.companion();
    REQUIRE(ghost);
    REQUIRE(ghost.rank() >= 6);
    CHECK(h.text == std::string(ghost->name) + ": \"Thank you for creating me, Mage!\"\n");
}

TEST_CASE("ghost companion: a player has one at a time; one that is dead, gone or no longer his doesn't count")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    Character first = s.summon();
    auto again = [&] {
        s.t.again();
        return s.t.mage.cast(SK_GHOST).text;
    };

    REQUIRE(first);
    const std::string refused =
            "You may not have more than one Ghost Companion (" + std::to_string(first.nr()) + ").\n";
    CHECK(again() == refused);
    CHECK(s.t.mage.mana_spent() == 0);

    first->npc_state.master = s.t.co.nr();
    CHECK(again() != refused);
    CHECK(s.t.c.companion() != first);
    banish(s.t.c.companion());

    first->npc_state.master = s.t.c.nr();
    s.t.c->player.companion = first.nr();
    first->flags |= CF_BODY;
    CHECK(again() != refused);
    banish(s.t.c.companion());

    first->flags &= ~CF_BODY;
    s.t.c->player.companion = first.nr();
    banish(first);
    CHECK(again() != refused);
}

TEST_CASE("ghost companion: an NPC's ghost stays five minutes, and he may have several")
{
    SpellWorld w;
    define_companion();
    Character npc = plain_npc("Summoner");
    auto ghosts = [&] {
        std::vector<Character> out;
        for (Character c : Character::all()) {
            if (c->temp == CT_COMPANION && c->npc_state.master == npc.nr()) {
                out.push_back(c);
            }
        }
        return out;
    };

    globals()->ticker = 5000;
    set_skill(npc, SK_GHOST, 110);
    for (int n = 0; n < 2; n++) {
        end_spells(npc);
        next_roll(GOOD_ROLL);
        npc.use_skill(SK_GHOST);
    }
    REQUIRE(ghosts().size() == 2);
    CHECK(ghosts()[0]->npc.die_at == 5000 + minutes(5));
    CHECK(ghosts()[1]->npc.die_at == 5000 + minutes(5));
    CHECK(npc->player.companion == 0);
}

TEST_CASE(
        "ghost companion: build mode, an unseen target, exhaustion, a target one may not attack and missing mana stop "
        "it before it costs anything")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc());
    Two &t = s.t;

    t.c->flags |= CF_BUILDMODE;
    CHECK(t.mage.cast(SK_GHOST).text == "Not in build mode.\n");
    t.c->flags &= ~CF_BUILDMODE;
    {
        OutOfSight away(t.co);
        CHECK(t.mage.cast(SK_GHOST, t.co).text == "You cannot see your target.\n");
    }
    CHECK(t.mage.mana_spent() == 0);
    check_exhaustion_and_mana(t.mage, SK_GHOST, 45);

    Tile::at(t.c->x, t.c->y)->flags |= MF_NOFIGHT;
    Heard h;
    const std::string log = logged([&] { h = t.mage.cast(SK_GHOST, t.co); });
    CHECK(h.text == "You can't attack anyone here!\n");
    CHECK(log.find("Prevented from attacking Other (" + std::to_string(t.co.nr()) + ")") != std::string::npos);
    CHECK(t.mage.mana_spent() == 0);
    CHECK_FALSE(t.c.companion());
}

TEST_CASE(
        "ghost companion: the focus holds on a roll up to 15; a target sensing more than five above the skill notices "
        "a failure and turns on the caster")
{
    SpellWorld w;
    define_companion();
    Summoner s(other_npc(), 100);
    Two &t = s.t;

    t.mage.cast(SK_GHOST, {}, 15);
    REQUIRE(t.c.companion());
    banish(t.c.companion());
    t.c->player.companion = 0;
    t.again();
    CHECK(t.mage.cast(SK_GHOST, {}, 16).text == "You lost your focus!\n");
    CHECK_FALSE(t.c.companion());
    CHECK(t.mage.mana_spent() == 45);
    CHECK(exhausted_for(t.c) == 0);

    t.co->skill[SK_SENSE][ST_TOTAL] = 105;
    t.mage.cast(SK_GHOST, t.co, BAD_ROLL);
    CHECK(t.other.hear().text.empty());
    CHECK_FALSE(is_enemy(t.co, t.c));
    t.co->skill[SK_SENSE][ST_TOTAL] = 106;
    t.mage.cast(SK_GHOST, t.co, BAD_ROLL);
    CHECK(t.other.hear().text == "the mage tried to cast ghost companion on you but failed.\n");
    CHECK(is_enemy(t.co, t.c));

    t.again();
    t.co->flags |= CF_SPELLIGNORE;
    t.mage.cast(SK_GHOST, t.co, BAD_ROLL);
    CHECK_FALSE(is_enemy(t.co, t.c));
}

TEST_CASE("ghost companion: in the gatekeeper's room one fights alone, and pays nothing")
{
    SpellWorld w;
    define_companion();
    Mage mage;

    set_skill(mage.c, SK_GHOST, 100);
    auto alone = [&](int x, int y) {
        game().map.remove(mage.c);
        REQUIRE(mage.c.place_at(x, y));
        end_spells(mage.c);
        mage.rest();
        mage.hear();
        const bool refused = mage.cast(SK_GHOST).text == "You must fight this battle alone.\n";
        CHECK(mage.mana_spent() == (refused ? 0 : 45));
        CHECK(refused == !mage.c.companion());
        if (mage.c.companion()) {
            banish(mage.c.companion());
            mage.c->player.companion = 0;
        }
        return refused;
    };

    CHECK(alone(39, 594));
    CHECK(alone(47, 601));
    CHECK_FALSE(alone(38, 597));
    CHECK_FALSE(alone(48, 597));
    CHECK_FALSE(alone(43, 593));
    CHECK_FALSE(alone(43, 602));
}

TEST_CASE("ghost companion: with no room beside the caster it cannot come")
{
    SpellWorld w;
    define_companion();
    Mage mage;

    set_skill(mage.c, SK_GHOST, 100);
    for (int y = ARENA_Y - 5; y <= ARENA_Y + 5; y++) {
        for (int x = ARENA_X - 5; x <= ARENA_X + 5; x++) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
    }
    CHECK(mage.cast(SK_GHOST).text == "The ghost companion could not materialize.\n");
    CHECK_FALSE(mage.c.companion());
    int left = 0;
    for (Character c : Character::all()) {
        left += c->temp == CT_COMPANION;
    }
    CHECK(left == 0);
    CHECK(exhausted_for(mage.c) == 0);
}
