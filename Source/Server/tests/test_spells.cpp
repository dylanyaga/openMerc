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
 * The spells on a target: the good ones (game/skills/targeted*.cpp: light, protect, enhance, bless, magic shield, heal)
 * and those against an enemy (game/skills/hostile*.cpp: curse, stun, blast), used by a caster and cast by a scroll,
 * each by what it costs, whom it reaches, what it leaves on him and what everyone is told, on a blank world.
 */
#include "testutil.h"

#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/kinds.h"

#include "spellcaster.h"

namespace {

using Ints = std::vector<int>;
using Glows = std::set<int>;

/* a caster and another player one tile below, who hears too; their references differ from their names, to tell which one
   a text uses */
struct Pair {
    Mage mage;
    Witness friend_;
    Character c, co;

    Pair() : friend_(plain_player("Friend", ARENA_X, ARENA_Y + 1), MAXPLAYER - 2), c(mage.c), co(friend_.c)
    {
        copy_text(c->reference, "the mage");
        copy_text(co->reference, "the friend");
        c->sound = 64;
        co->sound = 128;
        messages(mage.ear); /* the friend's arrival */
    }
    void again()
    {
        end_spells(c);
        end_spells(co);
        clear_effects();
        mage.rest();
        mage.hear();
        friend_.hear();
    }
};

/* a caster and an NPC two tiles to the right, who hears too */
struct Fight {
    Mage mage;
    Witness foe;
    Character c, co;

    Fight() : foe(plain_npc("Foe", ARENA_X + 2), MAXPLAYER - 2), c(mage.c), co(foe.c)
    {
        copy_text(c->reference, "the mage");
        copy_text(co->reference, "the foe");
        c->sound = 64;
        co->sound = 128;
        again();
    }
    void again()
    {
        end_spells(c);
        end_spells(co);
        clear_effects();
        mage.rest();
        co->a_hp = 500 * 1000;
        forget_enemies(co);
        mage.hear();
        foe.hear();
    }
};

struct GoodSpell {
    int skill, mana, exhaust;
    const char *felt, *cast_on_you, *failed, *seen, *log_self, *log_on;
    int visual;
};

const GoodSpell light = {SK_LIGHT,
                         5,
                         TICKS / 4,
                         "You start to emit light.\n",
                         "the mage cast light on you.\n",
                         "the mage tried to cast light on you but failed.\n",
                         "Friend starts to emit light.\n",
                         "Cast Light",
                         "Cast Light on Friend",
                         SPELL_VISUAL_LIGHT};
const GoodSpell protect = {SK_PROTECT,
                           15,
                           TICKS / 2,
                           "You feel protected.\n",
                           "the mage cast protect on you.\n",
                           "the mage tried to cast protect on you but failed.\n",
                           "Friend is now protected.\n",
                           "Cast Protect",
                           "Cast Protect on Friend",
                           SPELL_VISUAL_PROTECT};
const GoodSpell enhance = {SK_ENHANCE,
                           15,
                           TICKS / 2,
                           "Your weapon feels stronger.\n",
                           "the mage cast enhance weapon on you.\n",
                           "the mage tried to cast enhance weapon on you but failed.\n",
                           "Friend's weapon is now stronger.\n",
                           "Cast Enhance",
                           "Cast Enhance on Friend",
                           SPELL_VISUAL_ENHANCE};
const GoodSpell bless = {SK_BLESS,
                         35,
                         TICKS,
                         "You have been blessed.\n",
                         "the mage cast bless on you.\n",
                         "the mage tried to cast bless on you but failed.\n",
                         "Friend was blessed.\n",
                         "Cast Bless",
                         "Cast Bless on Friend",
                         SPELL_VISUAL_BLESS};
const GoodSpell heal = {SK_HEAL,
                        25,
                        seconds(2),
                        "You have been healed.\n",
                        "the mage cast heal on you.\n",
                        "the mage tried to cast heal on you but failed.\n",
                        "Friend was healed.\n",
                        "Cast Heal",
                        "Cast Heal on Friend",
                        SPELL_VISUAL_HEAL};
const GoodSpell shield = {SK_MSHIELD,
                          25,
                          seconds(3),
                          "Magic Shield active!\n",
                          "the mage cast magic shield on you.\n",
                          nullptr,
                          "Friend's Magic Shield activated.\n",
                          "Cast Magic Shield",
                          "Cast Magic Shield on Friend",
                          SPELL_VISUAL_MSHIELD};

const GoodSpell on_others[] = {light, protect, enhance, bless, heal};
const GoodSpell all_good[] = {light, protect, enhance, bless, heal, shield};

} // namespace

/* ---- the good spells ---- */

TEST_CASE("good spells: cast on oneself, each costs its mana and exhaustion, says what is felt, sounds and shows its "
          "picture")
{
    SpellWorld w;
    Pair p;

    for (const GoodSpell &s : all_good) {
        INFO("spell ", s.skill);
        p.again();
        set_skill(p.c, s.skill, 100);
        Heard h;
        const std::string log = logged([&] { h = p.mage.cast(s.skill); });

        CHECK(h.text == s.felt);
        CHECK(h.sounds == Ints{64 + SND_CAST});
        CHECK(p.mage.mana_spent() == s.mana);
        CHECK(exhausted_for(p.c) == s.exhaust);
        CHECK(pictures(p.c) == Ints{s.visual});
        CHECK(glows(p.c) == Glows{FX_GOODMAGIC, FX_CASTERMAGIC});
        CHECK(log.find(std::string(s.log_self) + "\n") != std::string::npos);
        CHECK(p.friend_.hear().text.empty());
    }
}

TEST_CASE("good spells: an NPC casting on himself leaves no line in the log")
{
    SpellWorld w;
    Character npc = plain_npc("Priest");

    set_skill(npc, SK_BLESS, 100);
    const std::string log = logged([&] {
        next_roll(GOOD_ROLL);
        npc.use_skill(SK_BLESS);
    });

    CHECK(spell_on(npc, SK_BLESS));
    CHECK(log.find("Cast Bless") == std::string::npos);
}

TEST_CASE("good spells: cast on another, he feels it, the caster is told of it, both hear and show it, and only the "
          "caster is exhausted")
{
    SpellWorld w;
    Pair p;

    for (const GoodSpell &s : on_others) {
        INFO("spell ", s.skill);
        p.again();
        set_skill(p.c, s.skill, 100);
        Heard h;
        const std::string log = logged([&] { h = p.mage.cast(s.skill, p.co); });

        CHECK(p.friend_.hear().text == s.felt);
        CHECK(h.text == s.seen);
        CHECK(p.mage.mana_spent() == s.mana);
        CHECK(exhausted_for(p.c) == s.exhaust);
        CHECK(exhausted_for(p.co) == 0);
        CHECK(pictures(p.co) == Ints{s.visual});
        CHECK(pictures(p.c) == Ints{s.visual | SPELL_VISUAL_CASTER});
        CHECK(glows(p.co) == Glows{FX_GOODMAGIC});
        CHECK(glows(p.c) == Glows{FX_CASTERMAGIC});
        CHECK(log.find(s.log_on) != std::string::npos);
        if (s.skill != SK_HEAL) {
            CHECK(spell_on(p.co, s.skill));
            CHECK_FALSE(spell_on(p.c, s.skill));
        }
    }
}

TEST_CASE("good spells: caster and target both hear the caster's sound")
{
    SpellWorld w;
    Pair p;

    set_skill(p.c, SK_BLESS, 100);
    CHECK(p.mage.cast(SK_BLESS, p.co).sounds == Ints{64 + SND_CAST});
    CHECK(p.friend_.hear().sounds == Ints{64 + SND_CAST});
}

TEST_CASE("good spells: light on another is seen by everyone around, not by the one who shines")
{
    SpellWorld w;
    Pair p;
    Witness bystander(plain_player("Bystander", ARENA_X + 5), MAXPLAYER - 3);

    set_skill(p.c, SK_LIGHT, 100);
    set_skill(p.c, SK_BLESS, 100);
    p.again();
    p.mage.cast(SK_LIGHT, p.co);
    CHECK(bystander.hear().text == light.seen);
    CHECK_FALSE(p.friend_.hear().has(light.seen));

    p.again();
    p.mage.cast(SK_BLESS, p.co);
    CHECK(bystander.hear().text.empty());
}

TEST_CASE("good spells: a target whose Sense Magic comes within ten of the spell's power is told who cast it")
{
    SpellWorld w;
    Pair p;

    for (const GoodSpell &s : on_others) {
        INFO("spell ", s.skill);
        set_skill(p.c, s.skill, 100);
        p.again();
        p.co->skill[SK_SENSE][ST_TOTAL] = 90;
        p.mage.cast(s.skill, p.co);
        CHECK_FALSE(p.friend_.hear().has(s.cast_on_you));

        p.again();
        p.co->skill[SK_SENSE][ST_TOTAL] = 91;
        p.mage.cast(s.skill, p.co);
        Heard h = p.friend_.hear();
        CHECK(h.has(s.cast_on_you));
        CHECK_FALSE(h.has(s.felt));
    }
}

TEST_CASE("good spells: a lost focus costs the mana but does nothing and exhausts nobody; only a target sensing more "
          "than five above the skill notices")
{
    SpellWorld w;
    Pair p;

    for (const GoodSpell &s : on_others) {
        INFO("spell ", s.skill);
        set_skill(p.c, s.skill, 100);
        p.again();
        p.co->skill[SK_SENSE][ST_TOTAL] = 105;
        CHECK(p.mage.cast(s.skill, p.co, BAD_ROLL).text == "You lost your focus!\n");
        CHECK(p.mage.mana_spent() == s.mana);
        CHECK(p.friend_.hear().text.empty());
        CHECK(spell_count(p.c) == 0);
        CHECK(spell_count(p.co) == 0);
        CHECK(pictures(p.co).empty());

        p.again();
        p.co->skill[SK_SENSE][ST_TOTAL] = 106;
        p.mage.cast(s.skill, p.co, BAD_ROLL);
        CHECK(p.friend_.hear().text == s.failed);
    }
    /* on oneself there is nobody else to notice */
    p.again();
    p.c->skill[SK_SENSE][ST_TOTAL] = 200;
    CHECK(p.mage.cast(SK_BLESS, {}, BAD_ROLL).text == "You lost your focus!\n");
}

TEST_CASE("good spells: the focus holds on a roll of 18, one in twenty fails")
{
    SpellWorld w;
    Pair p;

    set_skill(p.c, SK_BLESS, 100);
    CHECK(p.mage.cast(SK_BLESS, {}, 18).text == bless.felt);
}

TEST_CASE("good spells: a target out of sight, a caster still exhausted or one without the mana casts nothing and pays "
          "nothing")
{
    SpellWorld w;
    Pair p;

    for (const GoodSpell &s : all_good) {
        INFO("spell ", s.skill);
        set_skill(p.c, s.skill, 100);
        if (s.skill != SK_MSHIELD) { /* that goes to the caster whoever is chosen */
            p.again();
            OutOfSight away(p.co);
            CHECK(p.mage.cast(s.skill, p.co).text == "You cannot see your target.\n");
            CHECK(p.mage.mana_spent() == 0);
        }

        p.again();
        add_exhaust(p.c, 100);
        CHECK(p.mage.cast(s.skill).text == "You are still exhausted from your last spell!\n");
        CHECK(p.mage.mana_spent() == 0);
        CHECK(exhausted_for(p.c) == 100);

        p.again();
        p.c->a_mana = s.mana * 1000 - 1;
        CHECK(p.mage.cast(s.skill).text == "You don't have enough mana.\n");
        CHECK(p.c->a_mana == s.mana * 1000 - 1);
        CHECK(spell_count(p.c) == 0);

        p.again();
        p.c->a_mana = s.mana * 1000; /* exactly enough */
        CHECK(p.mage.cast(s.skill).text == s.felt);
        CHECK(p.c->a_mana == 0);
    }
}

TEST_CASE("good spells: aimed at a monster they turn on the caster, except light; his own companion gets them")
{
    SpellWorld w;
    Mage mage;
    Witness beast(plain_npc("Beast", ARENA_X, ARENA_Y + 1), MAXPLAYER - 2);
    Character c = mage.c, npc = beast.c;

    for (const GoodSpell &s : {protect, enhance, bless, heal}) {
        INFO("spell ", s.skill);
        set_skill(c, s.skill, 100);
        end_spells(c);
        npc->npc_state.master = 0;
        CHECK(mage.cast(s.skill, npc).text == "Changed target of spell from Beast to Mage.\n" + std::string(s.felt));
        CHECK(beast.hear().text.empty());

        end_spells(c);
        end_spells(npc);
        npc->npc_state.master = c.nr();
        mage.cast(s.skill, npc);
        CHECK(beast.hear().text == s.felt);
    }

    npc->npc_state.master = 0;
    set_skill(c, SK_LIGHT, 100);
    end_spells(c);
    mage.cast(SK_LIGHT, npc);
    CHECK(spell_on(npc, SK_LIGHT));
}

TEST_CASE("good spells: an NPC may cast them on anyone")
{
    SpellWorld w;
    Character priest = plain_npc("Priest"), other = plain_npc("Other", ARENA_X + 1);

    set_skill(priest, SK_BLESS, 100);
    priest->skill_target1 = (unsigned short)other.nr();
    next_roll(GOOD_ROLL);
    priest.use_skill(SK_BLESS);
    CHECK(spell_on(other, SK_BLESS));
}

TEST_CASE("good spells: magic shield is the caster's own, whoever he has chosen")
{
    SpellWorld w;
    Pair p;

    set_skill(p.c, SK_MSHIELD, 100);
    CHECK(p.mage.cast(SK_MSHIELD, p.co).text == shield.felt);
    CHECK(spell_on(p.c, SK_MSHIELD));
    CHECK_FALSE(spell_on(p.co, SK_MSHIELD));
}

TEST_CASE("buffs: what each spell gives, for how long, and its icon")
{
    SpellWorld w;
    Pair p;
    auto on_self = [&](int nr, int level) {
        p.again();
        set_skill(p.c, nr, level);
        p.mage.cast(nr);
        Item it = spell_on(p.c, nr);
        REQUIRE(it);
        CHECK(it.has(IF_SPELL));
        CHECK(it->carried == p.c.nr());
        CHECK(it->duration == it->active);
        return it;
    };

    Item it = on_self(SK_LIGHT, 40);
    CHECK(std::string(it->name) == "Light");
    CHECK(it->sprite[1] == 85);
    CHECK(it->light[1] == 160);
    CHECK(it->power == 40);
    CHECK(it->active == (unsigned)minutes(30));
    CHECK(on_self(SK_LIGHT, 62)->light[1] == 248);
    CHECK(on_self(SK_LIGHT, 63)->light[1] == 250); /* the most a light gives */

    it = on_self(SK_PROTECT, 100);
    CHECK(std::string(it->name) == "Protection");
    CHECK(it->sprite[1] == 86);
    CHECK(it->armor[1] == 29);
    CHECK(it->power == 100);
    CHECK(it->active == (unsigned)minutes(10));

    it = on_self(SK_ENHANCE, 100);
    CHECK(std::string(it->name) == "Enhance Weapon");
    CHECK(it->sprite[1] == 87);
    CHECK(it->weapon[1] == 29);
    CHECK(it->power == 100);
    CHECK(it->active == (unsigned)minutes(10));

    it = on_self(SK_BLESS, 100);
    CHECK(std::string(it->name) == "Bless");
    CHECK(it->sprite[1] == 88);
    for (int n = 0; n < MAXATTRIB; n++) {
        CHECK(it->attrib[n][IB_ACTIVE] == 23);
    }
    CHECK(it->power == 100);
    CHECK(it->active == (unsigned)minutes(10));

    /* the shield lasts by its power, and is as strong as it lasts */
    it = on_self(SK_MSHIELD, 100);
    CHECK(std::string(it->name) == "Magic Shield");
    CHECK(it->sprite[1] == 95);
    CHECK(it->armor[1] == 26);
    CHECK(it->power == 100);
    CHECK(it->active == 25600u);
}

TEST_CASE("buffs: race and moon change what the caster gives")
{
    SpellWorld w;
    Pair p;

    p.c->kindred = KIN_SORCERER | KIN_MALE; /* a tenth more */
    for (int nr : {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_MSHIELD}) {
        INFO("spell ", nr);
        set_skill(p.c, nr, 100);
        p.again();
        p.mage.cast(nr);
        CHECK(spell_on(p.c, nr)->power == 110);
    }
    CHECK(spell_on(p.c, SK_MSHIELD)->active == 28160u);
    globals()->newmoon = 1; /* and 15 of 100 less */
    p.again();
    p.mage.cast(SK_PROTECT);
    CHECK(spell_on(p.c, SK_PROTECT)->power == 95);
    CHECK(spell_on(p.c, SK_PROTECT)->armor[1] == 95 / 4 + 4);
}

TEST_CASE("buffs: a spell stronger than the target's attributes together is weakened to them, and the caster told; "
          "light and magic shield are not")
{
    SpellWorld w;
    Pair p;

    for (Character who : {p.c, p.co}) {
        for (int n = 0; n < MAXATTRIB; n++) {
            who->attrib[n][ST_BARE] = 16; /* 80 together */
        }
    }
    for (const GoodSpell &s : {protect, enhance, bless}) {
        INFO("spell ", s.skill);
        set_skill(p.c, s.skill, 81);
        p.again();
        CHECK(p.mage.cast(s.skill).text ==
              "You are not powerful enough to use the full strength of this spell.\n" + std::string(s.felt));
        CHECK(spell_on(p.c, s.skill)->power == 80);

        p.again();
        CHECK(p.mage.cast(s.skill, p.co).text ==
              "Seeing that the friend is not powerful enough for your spell, you reduced its strength.\n" +
                      std::string(s.seen));
        CHECK(spell_on(p.co, s.skill)->power == 80);

        set_skill(p.c, s.skill, 80);
        p.again();
        CHECK(p.mage.cast(s.skill).text == s.felt);
        CHECK(spell_on(p.c, s.skill)->power == 80);
    }
    for (const GoodSpell &s : {light, shield}) {
        INFO("spell ", s.skill);
        set_skill(p.c, s.skill, 100);
        p.again();
        CHECK(p.mage.cast(s.skill).text == s.felt);
        CHECK(spell_on(p.c, s.skill)->power == 100);
    }
}

TEST_CASE("buffs: twenty stronger spells on the target keep a new one off, and the caster hears of the interference")
{
    SpellWorld w;
    Pair p;
    const char *names[] = {"Light", "Protection", "Enhance Weapon", "Bless"};
    const int spells[] = {SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS};

    for (int k = 0; k < 4; k++) {
        INFO("spell ", names[k]);
        p.again();
        fill_spells(p.co, 200);
        CHECK(spell(spells[k])->cast(p.c, p.co, 100) == 0);
        CHECK(p.mage.hear().text == "Magical interference neutralised the " + std::string(names[k]) + "'s effect.\n");
        CHECK(p.friend_.hear().text.empty());
        CHECK_FALSE(spell_on(p.co, spells[k]));
        CHECK(pictures(p.co).empty());

        fill_spells(p.c, 200);
        CHECK(spell(spells[k])->cast(p.c, p.c, 100) == 0);
        CHECK(pictures(p.c).empty());

        fill_spells(p.co, 50); /* weaker ones give way */
        CHECK(spell(spells[k])->cast(p.c, p.co, 100) == 1);
        CHECK(spell_on(p.co, spells[k]));
    }
}

TEST_CASE("buffs: without a template for spell items nothing is cast")
{
    SpellWorld w;
    Pair p;

    world.item_templates[IT_BLANK].used = USE_EMPTY;
    capture_stderr([&] { CHECK(spell(SK_BLESS)->cast(p.c, p.co, 100) == 0); });
    CHECK(spell_count(p.co) == 0);
    CHECK(p.friend_.hear().text.empty());
}

TEST_CASE("light: casting it counts as talking, and a player casting too fast is stopped before he pays")
{
    SpellWorld w;
    Mage mage;

    set_skill(mage.c, SK_LIGHT, 100);
    mage.c->player.say_count = MAXSAY - CNTSAY;
    CHECK(mage.cast(SK_LIGHT).text == light.felt);
    CHECK(mage.c->player.say_count == MAXSAY);

    end_spells(mage.c);
    mage.rest();
    mage.c->player.say_count = MAXSAY - CNTSAY + 1;
    CHECK(mage.cast(SK_LIGHT).text == "Oops, you're a bit too fast for me!\n");
    CHECK(mage.mana_spent() == 0);
    CHECK(spell_count(mage.c) == 0);
    CHECK(mage.c->player.say_count == MAXSAY + 1); /* the refused one counts too */

    /* an NPC never talks too much */
    Character npc = plain_npc("Lamp", ARENA_X + 3);
    set_skill(npc, SK_LIGHT, 100);
    npc->player.say_count = MAXSAY;
    next_roll(GOOD_ROLL);
    npc.use_skill(SK_LIGHT);
    CHECK(spell_on(npc, SK_LIGHT));
}

TEST_CASE("heal: two and a half hit points for each point of power, never above the maximum; race and moon only change "
          "the healing of another")
{
    SpellWorld w;
    Pair p;

    set_skill(p.c, SK_HEAL, 100);
    p.c->kindred = KIN_SORCERER | KIN_MALE;
    p.c->a_hp = 10 * 1000;
    p.mage.cast(SK_HEAL);
    CHECK(p.c->a_hp == 260 * 1000);

    p.again();
    p.co->a_hp = 10 * 1000;
    p.mage.cast(SK_HEAL, p.co);
    CHECK(p.co->a_hp == 285 * 1000);

    p.again();
    p.co->a_hp = 400 * 1000;
    p.mage.cast(SK_HEAL, p.co);
    CHECK(p.co->a_hp == 500 * 1000);

    p.again();
    p.c->a_hp = 499 * 1000;
    p.mage.cast(SK_HEAL);
    CHECK(p.c->a_hp == 500 * 1000);
}

/* ---- the spells against an enemy ---- */

TEST_CASE("curse: takes a third of its power from every attribute for two minutes")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_CURSE, 100);
    Heard h;
    const std::string log = logged([&] { h = f.mage.cast(SK_CURSE, f.co); });
    Item it = spell_on(f.co, SK_CURSE);

    REQUIRE(it);
    CHECK(std::string(it->name) == "Curse");
    CHECK(it.has(IF_SPELL));
    CHECK(it->sprite[1] == 89);
    CHECK(it->power == 100);
    CHECK(it->duration == (unsigned)minutes(2));
    CHECK(it->active == (unsigned)minutes(2));
    for (int n = 0; n < MAXATTRIB; n++) {
        CHECK(it->attrib[n][IB_ACTIVE] == -33);
    }
    CHECK(h.text == "Foe was cursed.\n");
    CHECK(h.sounds == Ints{64 + SND_CAST});
    Heard theirs = f.foe.hear();
    CHECK(theirs.text == "You have been cursed.\n");
    CHECK(theirs.sounds == Ints{64 + SND_HOSTILE_SPELL});
    CHECK(f.mage.mana_spent() == 35);
    CHECK(exhausted_for(f.c) == seconds(4));
    CHECK(pictures(f.co) == Ints{SPELL_VISUAL_CURSE});
    CHECK(pictures(f.c) == Ints{SPELL_VISUAL_CURSE_CAST});
    CHECK(glows(f.co) == Glows{FX_EVILMAGIC});
    CHECK(glows(f.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Curse on Foe") != std::string::npos);
    CHECK(is_enemy(f.co, f.c));
}

TEST_CASE("stun: lasts a second longer than its power in ticks")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_STUN, 100);
    Heard h;
    const std::string log = logged([&] { h = f.mage.cast(SK_STUN, f.co); });
    Item it = spell_on(f.co, SK_STUN);

    REQUIRE(it);
    CHECK(std::string(it->name) == "Stun");
    CHECK(it.has(IF_SPELL));
    CHECK(it->sprite[1] == 91);
    CHECK(it->power == 100);
    CHECK(it->duration == 118u);
    CHECK(it->active == 118u);
    CHECK(h.text == "the foe was stunned.\n");
    CHECK(h.sounds == Ints{64 + SND_CAST});
    Heard theirs = f.foe.hear();
    CHECK(theirs.text == "You have been stunned.\n");
    CHECK(theirs.sounds == Ints{64 + SND_HOSTILE_SPELL});
    CHECK(f.mage.mana_spent() == 20);
    CHECK(exhausted_for(f.c) == seconds(3));
    CHECK(pictures(f.co) == Ints{SPELL_VISUAL_STUN});
    CHECK(pictures(f.c) == Ints{SPELL_VISUAL_STUN_CAST});
    CHECK(glows(f.co) == Glows{FX_EVILMAGIC});
    CHECK(glows(f.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Stun on Foe") != std::string::npos);
    CHECK(is_enemy(f.co, f.c));
}

TEST_CASE("blast: does twice its power, less the armor, three quarters of a hit point a point, and leaves the caster "
          "exhausted for six seconds")
{
    SpellWorld w;
    Fight f;
    Witness bystander(plain_player("Bystander", ARENA_X + 5, ARENA_Y + 5), MAXPLAYER - 3);

    set_skill(f.c, SK_BLAST, 100);
    f.co->armor = 40;
    f.again();
    bystander.hear();
    Heard h;
    const std::string log = logged([&] { h = f.mage.cast(SK_BLAST, f.co); });

    CHECK(f.co->a_hp == (500 - 120) * 1000);
    CHECK(f.c->points_tot > 0); /* experience, as for a blow */
    CHECK(h.text == "You blast the foe for 120 HP.\n");
    CHECK(h.sounds == Ints{64 + SND_BLAST});
    CHECK(f.foe.hear().sounds == Ints{64 + SND_BLAST});
    CHECK(bystander.hear().sounds == Ints{64 + SND_BLAST});
    CHECK(f.mage.mana_spent() == 200 / 8 + 5);
    CHECK(exhausted_for(f.c) == seconds(6));
    CHECK(pictures(f.co) == Ints{SPELL_VISUAL_BLAST});
    CHECK(pictures(f.c) == Ints{SPELL_VISUAL_BLAST_CAST});
    CHECK(glows(f.co) == Glows{FX_EVILMAGIC});
    CHECK(glows(f.c) == Glows{FX_CASTERMAGIC});
    CHECK(log.find("Cast Blast on Foe") != std::string::npos);
    CHECK(is_enemy(f.co, f.c));
}

TEST_CASE("blast: armor as strong as the blast is not penetrated")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_BLAST, 50);
    f.co->armor = 100;
    CHECK(f.mage.cast(SK_BLAST, f.co).text == "You cannot penetrate the foe's armor.\n");
    CHECK(f.co->a_hp == 500 * 1000);

    f.again();
    f.co->armor = 98; /* 2 points through: one and a half hit points */
    CHECK(f.mage.cast(SK_BLAST, f.co).text == "You blast the foe for 1 HP.\n");
    CHECK(f.co->a_hp == 500 * 1000 - 1500);
}

TEST_CASE("blast: a Harakim player pays a third of the mana, a Harakim NPC all of it")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_BLAST, 100);
    f.c->kindred = KIN_HARAKIM | KIN_MALE;
    f.mage.cast(SK_BLAST, f.co);
    CHECK(f.mage.mana_spent() == 30 / 3);

    f.again();
    f.c->kindred = KIN_ARCHHARAKIM | KIN_MALE; /* its power is 105 */
    f.mage.cast(SK_BLAST, f.co);
    CHECK(f.mage.mana_spent() == (210 / 8 + 5) / 3);

    f.co->kindred = KIN_HARAKIM | KIN_MALE;
    set_skill(f.co, SK_BLAST, 100);
    f.co->skill_target1 = (unsigned short)f.c.nr();
    next_roll(GOOD_ROLL);
    f.co.use_skill(SK_BLAST);
    CHECK(f.co->a_mana == 970 * 1000);
}

TEST_CASE("blast: a target whose client lags cannot be blasted, but can be cursed")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_BLAST, 100);
    set_skill(f.c, SK_CURSE, 100);
    f.co->flags |= CF_STONED;
    CHECK(f.mage.cast(SK_BLAST, f.co).text == "Your target is lagging. Try again later.\n");
    CHECK(f.mage.mana_spent() == 0);
    CHECK(f.co->a_hp == 500 * 1000);
    CHECK(f.mage.cast(SK_CURSE, f.co).text == "Foe was cursed.\n");
}

TEST_CASE("blast: a kill leaves its picture on the spot where the victim stood")
{
    SpellWorld w;
    Fight f;
    const int x = f.co->x, y = f.co->y;

    set_skill(f.c, SK_BLAST, 100);
    f.co->a_hp = 1000;
    capture_stderr([&] { f.mage.cast(SK_BLAST, f.co); });
    CHECK(f.co.is_body());

    /* a player goes to his temple at once: the picture does not go with him */
    Witness victim(plain_player("Victim", ARENA_X, ARENA_Y + 3), MAXPLAYER - 3);
    victim.c->temple_x = ARENA_X + 20;
    victim.c->temple_y = ARENA_Y + 20;
    int seen = 0;
    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];
        const bool here = fx.data[FXD_X] == (unsigned)x && fx.data[FXD_Y] == (unsigned)y;
        if (fx.used && fx.type == FX_SPELLVISUAL && here) {
            seen = (int)fx.data[FXD_VISUAL];
        }
    }
    CHECK(seen == SPELL_VISUAL_BLAST_KILL);

    clear_effects();
    end_spells(f.c);
    f.mage.rest();
    f.c->kindred |= KIN_PURPLE;
    victim.c->kindred |= KIN_PURPLE;
    victim.c->a_hp = 1000;
    victim.c->luck = 0;
    capture_stderr([&] { f.mage.cast(SK_BLAST, victim.c); });
    CHECK(victim.c->x != ARENA_X);
    bool left_there = false;
    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];
        if (fx.used && fx.type == FX_SPELLVISUAL && fx.data[FXD_VISUAL] == SPELL_VISUAL_BLAST_KILL) {
            left_there = fx.data[FXD_X] == (unsigned)ARENA_X && fx.data[FXD_Y] == (unsigned)ARENA_Y + 3;
        }
    }
    CHECK(left_there);
}

namespace {

struct Hostility {
    int skill, mana;
    const char *not_self, *failed, *cast_on_you, *felt, *seen;
};

const Hostility curse = {SK_CURSE,
                         35,
                         "You cannot curse yourself!\n",
                         "the mage tried to cast curse on you but failed.\n",
                         "the mage cast curse on you.\n",
                         "You have been cursed.\n",
                         "Foe was cursed.\n"};
const Hostility stun = {SK_STUN,
                        20,
                        "You cannot stun yourself!\n",
                        "the mage tried to cast stun on you but failed.\n",
                        "the mage cast stun on you.\n",
                        "You have been stunned.\n",
                        "the foe was stunned.\n"};
const Hostility blast = {
        SK_BLAST, 30, "You cannot blast yourself!\n",   "the mage tried to cast blast on you but failed.\n",
        "",       "", "You blast the foe for 150 HP.\n"};

const Hostility hostilities[] = {curse, stun, blast};

} // namespace

TEST_CASE("hostile spells: they go to the chosen target, else to whom the caster fights, and never to himself")
{
    SpellWorld w;
    Fight f;
    Witness other(plain_npc("Other", ARENA_X, ARENA_Y + 3), MAXPLAYER - 3);

    for (const Hostility &s : hostilities) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        f.c->attack_cn = (unsigned short)other.c.nr();
        CHECK(f.mage.cast(s.skill, f.co).text == s.seen);

        f.again();
        f.c->attack_cn = (unsigned short)f.co.nr();
        CHECK(f.mage.cast(s.skill).text == s.seen);

        f.again();
        f.c->attack_cn = 0;
        CHECK(f.mage.cast(s.skill).text == s.not_self);
        CHECK(f.mage.cast(s.skill, f.c).text == s.not_self);
        CHECK(f.mage.mana_spent() == 0);
        CHECK(spell_count(f.c) == 0);
    }
}

TEST_CASE("hostile spells: an unseen target, exhaustion or too little mana stops them before anything is paid")
{
    SpellWorld w;
    Fight f;

    for (const Hostility &s : hostilities) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        {
            OutOfSight away(f.co);
            CHECK(f.mage.cast(s.skill, f.co).text == "You cannot see your target.\n");
            CHECK(f.mage.mana_spent() == 0);
        }

        f.again();
        add_exhaust(f.c, 100);
        CHECK(f.mage.cast(s.skill, f.co).text == "You are still exhausted from your last spell!\n");
        CHECK(f.mage.mana_spent() == 0);
        CHECK(f.foe.hear().text.empty());

        f.again();
        f.c->a_mana = s.mana * 1000 - 1;
        CHECK(f.mage.cast(s.skill, f.co).text == "You don't have enough mana.\n");
        CHECK(f.c->a_mana == s.mana * 1000 - 1);
        CHECK(spell_count(f.co) == 0);

        f.again();
        f.c->a_mana = s.mana * 1000;
        CHECK(f.mage.cast(s.skill, f.co).text == s.seen);
        CHECK(f.c->a_mana == 0);
    }
}

TEST_CASE("hostile spells: where one may not attack nothing is cast, but Curse has already taken its mana (a quirk)")
{
    SpellWorld w;
    Fight f;

    Tile::at(f.c->x, f.c->y)->flags |= MF_NOFIGHT;
    for (const Hostility &s : hostilities) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        Heard h;
        const std::string log = logged([&] { h = f.mage.cast(s.skill, f.co); });

        CHECK(h.text == "You can't attack anyone here!\n");
        CHECK(f.mage.mana_spent() == (s.skill == SK_CURSE ? 35 : 0));
        CHECK(spell_count(f.co) == 0);
        CHECK(exhausted_for(f.c) == 0);
        CHECK(log.find("Prevented from attacking Foe (" + std::to_string(f.co.nr()) + ")") != std::string::npos);
        CHECK_FALSE(is_enemy(f.co, f.c));
    }
}

TEST_CASE("hostile spells: a lost focus costs the mana and nothing else; a target sensing more than five above the "
          "skill notices and turns on the caster")
{
    SpellWorld w;
    Fight f;

    for (const Hostility &s : hostilities) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        f.co->skill[SK_SENSE][ST_TOTAL] = 105;
        CHECK(f.mage.cast(s.skill, f.co, BAD_ROLL).text == "You lost your focus!\n");
        CHECK(f.mage.mana_spent() == s.mana);
        CHECK(spell_count(f.co) == 0);
        CHECK(f.co->a_hp == 500 * 1000);
        CHECK(exhausted_for(f.c) == 0);
        CHECK(f.foe.hear().text.empty());
        CHECK_FALSE(is_enemy(f.co, f.c));

        f.again();
        f.co->skill[SK_SENSE][ST_TOTAL] = 106;
        f.mage.cast(s.skill, f.co, BAD_ROLL);
        CHECK(f.foe.hear().text == s.failed);
        CHECK(is_enemy(f.co, f.c));

        f.again();
        f.co->flags |= CF_SPELLIGNORE; /* he hears of it but does not fight back */
        f.mage.cast(s.skill, f.co, BAD_ROLL);
        CHECK(f.foe.hear().text == s.failed);
        CHECK_FALSE(is_enemy(f.co, f.c));
        f.co->flags &= ~CF_SPELLIGNORE;
    }
}

TEST_CASE("hostile spells: a target ignoring spells is cursed and stunned without turning on the caster")
{
    SpellWorld w;
    Fight f;

    f.co->flags |= CF_SPELLIGNORE;
    for (const Hostility &s : {curse, stun}) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        f.mage.cast(s.skill, f.co);
        CHECK(spell_on(f.co, s.skill));
        CHECK_FALSE(is_enemy(f.co, f.c));
    }
}

TEST_CASE("hostile spells: the focus roll of Curse is ten, of Stun twelve, times the skill over the target's Resist; "
          "Blast asks no Resist")
{
    SpellWorld w;
    Fight f;
    struct {
        Hostility s;
        int resist, most;
    } rows[] = {{curse, 100, 10}, {curse, 80, 12}, {curse, 125, 8},  {curse, 50, 18}, {stun, 100, 12},
                {stun, 80, 15},   {stun, 120, 10}, {blast, 255, 18}, {blast, 0, 18}};

    for (auto &r : rows) {
        INFO("spell ", r.s.skill, " resist ", r.resist);
        set_skill(f.c, r.s.skill, 100);
        f.co->skill[SK_RESIST][ST_TOTAL] = (unsigned char)r.resist;
        f.again();
        CHECK(f.mage.cast(r.s.skill, f.co, r.most).text == r.s.seen);
        f.again();
        CHECK(f.mage.cast(r.s.skill, f.co, r.most + 1).text == "You lost your focus!\n");
    }
}

TEST_CASE("hostile spells: the immortal cannot be cursed or stunned: the caster loses his focus and his mana")
{
    SpellWorld w;
    Fight f;

    f.co->flags |= CF_IMMORTAL;
    for (const Hostility &s : {curse, stun}) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        CHECK(f.mage.cast(s.skill, f.co).text == "You lost your focus.\n");
        CHECK(f.mage.mana_spent() == s.mana);
        CHECK(exhausted_for(f.c) == 0);
        CHECK(spell_count(f.co) == 0);
        CHECK(spell(s.skill)->cast(f.c, f.co, 100) == 0);
        CHECK(spell_count(f.co) == 0);
    }
}

TEST_CASE("hostile spells: half the target's Immunity is taken from the power, then race and moon change it")
{
    SpellWorld w;
    Fight f;

    f.c->kindred = KIN_SORCERER | KIN_MALE;
    f.co->skill[SK_IMMUN][ST_TOTAL] = 100;
    for (int nr : {SK_CURSE, SK_STUN, SK_BLAST}) {
        set_skill(f.c, nr, 100);
    }
    f.again();
    f.mage.cast(SK_CURSE, f.co);
    CHECK(spell_on(f.co, SK_CURSE)->power == 55);
    CHECK(spell_on(f.co, SK_CURSE)->attrib[AT_WILL][IB_ACTIVE] == -18);
    f.again();
    f.mage.cast(SK_STUN, f.co);
    CHECK(spell_on(f.co, SK_STUN)->power == 55);
    CHECK(spell_on(f.co, SK_STUN)->active == 73u);
    f.again();
    CHECK(f.mage.cast(SK_BLAST, f.co).text == "You blast the foe for 82 HP.\n");
    CHECK(f.mage.mana_spent() == 110 / 8 + 5);
}

TEST_CASE("hostile spells: a target whose Sense Magic comes within ten of the power that is left is told who cast it")
{
    SpellWorld w;
    Fight f;

    f.co->skill[SK_IMMUN][ST_TOTAL] = 80; /* 60 of 100 is left */
    for (const Hostility &s : {curse, stun}) {
        INFO("spell ", s.skill);
        set_skill(f.c, s.skill, 100);
        f.again();
        f.co->skill[SK_SENSE][ST_TOTAL] = 50;
        f.mage.cast(s.skill, f.co);
        CHECK(f.foe.hear().text == s.felt);
        f.again();
        f.co->skill[SK_SENSE][ST_TOTAL] = 51;
        f.mage.cast(s.skill, f.co);
        CHECK(f.foe.hear().text == s.cast_on_you);
    }
}

TEST_CASE("hostile spells: twenty stronger spells keep them off; the target hears of a Stun all the same (a quirk), of "
          "a Curse not")
{
    SpellWorld w;
    Fight f;

    fill_spells(f.co, 200);
    CHECK(spell(SK_CURSE)->cast(f.c, f.co, 100) == 0);
    CHECK(f.mage.hear().text == "Magical interference neutralised the Curse's effect.\n");
    CHECK(f.foe.hear().text.empty());
    CHECK_FALSE(is_enemy(f.co, f.c));
    CHECK(pictures(f.co).empty());

    CHECK(spell(SK_STUN)->cast(f.c, f.co, 100) == 0);
    CHECK(f.mage.hear().text == "the foe was stunned.\nMagical interference neutralised the Stun's effect.\n");
    CHECK(f.foe.hear().text == stun.felt);
    CHECK(is_enemy(f.co, f.c));
    CHECK(pictures(f.co).empty());
    CHECK_FALSE(spell_on(f.co, SK_STUN));
}

TEST_CASE("hostile spells: without a template for spell items nothing is cast")
{
    SpellWorld w;
    Fight f;

    world.item_templates[IT_BLANK].used = USE_EMPTY;
    capture_stderr([&] {
        CHECK(spell(SK_CURSE)->cast(f.c, f.co, 100) == 0);
        CHECK(spell(SK_STUN)->cast(f.c, f.co, 100) == 0);
    });
    CHECK(f.foe.hear().text.empty());
}

TEST_CASE("hostile spells: those who fight the caster from the four tiles beside him are hit as well")
{
    SpellWorld w;
    Fight f; /* the target is two tiles away */
    struct Side {
        const char *name;
        int dx, dy;
        bool fights, hit;
        Character npc;
    } sides[] = {{"East", 1, 0, true, true, {}},     {"West", -1, 0, true, true, {}},   {"South", 0, 1, true, true, {}},
                 {"North", 0, -1, false, false, {}}, {"Corner", 1, 1, true, false, {}}, {"Far", 0, 2, true, false, {}}};

    for (Side &s : sides) {
        s.npc = plain_npc(s.name, ARENA_X + s.dx, ARENA_Y + s.dy);
    }
    for (const Hostility &h : hostilities) {
        INFO("spell ", h.skill);
        set_skill(f.c, h.skill, 100);
        f.again();
        for (Side &s : sides) {
            end_spells(s.npc);
            s.npc->a_hp = 500 * 1000;
            s.npc->attack_cn = s.fights ? (unsigned short)f.c.nr() : 0;
        }
        f.mage.cast(h.skill, f.co);
        for (Side &s : sides) {
            INFO("row: ", s.name);
            if (h.skill == SK_BLAST) { /* three quarters of the 200 the target gets: 150, so 112.5 hit points */
                CHECK(s.npc->a_hp == 500 * 1000 - (s.hit ? 112500 : 0));
            } else {
                CHECK((bool)spell_on(s.npc, h.skill) == s.hit);
            }
        }
    }
}

TEST_CASE("hostile spells: a target beside the caster who fights him is hit once")
{
    SpellWorld w;
    Fight f;
    Character near = plain_npc("Near", ARENA_X, ARENA_Y + 1);

    set_skill(f.c, SK_BLAST, 100);
    near->attack_cn = (unsigned short)f.c.nr();
    f.mage.cast(SK_BLAST, near);
    CHECK(near->a_hp == 350 * 1000);
}

TEST_CASE(
        "hostile spells: a curse or a stun reaches those beside the caster only if the skill and a die beat Resist and "
        "another die")
{
    SpellWorld w;
    Fight f;
    Character near = plain_npc("Near", ARENA_X, ARENA_Y + 1);
    auto rate = [&](int nr, int resist) {
        int hits = 0;

        near->skill[SK_RESIST][ST_TOTAL] = (unsigned char)resist;
        for (int n = 0; n < 1500; n++) {
            end_spells(f.c);
            end_spells(f.co);
            end_spells(near);
            clear_effects();
            f.mage.rest();
            near->attack_cn = (unsigned short)f.c.nr();
            f.c->skill_target1 = (unsigned short)f.co.nr();
            do {
                end_spells(f.co);
                end_spells(f.c);
                f.mage.rest();
                f.c.use_skill(nr);
            } while (!spell_on(f.co, nr)); /* a cast that kept its focus */
            hits += (bool)spell_on(near, nr);
            messages(f.mage.ear);
            messages(f.foe.ear);
        }
        return hits / 1500.0;
    };

    srandom(77);
    for (int nr : {SK_CURSE, SK_STUN}) {
        INFO("spell ", nr);
        set_skill(f.c, nr, 100);
        CHECK(rate(nr, 100) == doctest::Approx(190 / 400.0).epsilon(0.1));
        CHECK(rate(nr, 90) == doctest::Approx(345 / 400.0).epsilon(0.05));
        CHECK(rate(nr, 119) == 0.0);
        CHECK(rate(nr, 80) == 1.0);
    }
}

TEST_CASE("hostile spells: a purple player's attack on another player is remembered, even while he is exhausted; Blast "
          "only once it is allowed")
{
    SpellWorld w;
    Pair p;

    globals()->ticker = 5000;
    p.c->kindred |= KIN_PURPLE;
    auto remembered = [&](int nr) {
        p.again();
        set_skill(p.c, nr, 100);
        add_exhaust(p.c, 100);
        p.c->player.attack_time = p.c->player.attack_victim = 0;
        p.mage.cast(nr, p.co);
        const bool yes = p.c->player.attack_time == 5000 && p.c->player.attack_victim == p.co.nr();
        return yes;
    };

    /* the victim is not purple: nobody may attack him */
    CHECK(remembered(SK_CURSE));
    CHECK(remembered(SK_STUN));
    CHECK_FALSE(remembered(SK_BLAST));
    p.co->kindred |= KIN_PURPLE;
    CHECK(remembered(SK_BLAST));
}

/* ---- spell scrolls ---- */

namespace {

/* a scroll of this spell read by the mage at target: whether a charge was used up */
bool read_scroll(Mage &mage, int nr, Character target, int power, int roll = GOOD_ROLL)
{
    Item scroll = carry_item(mage.c, Carried::pack, 0, {.name = "scroll", .driver = IDR_SPELLSCROLL});

    SpellData(scroll).set_spell(nr);
    SpellData(scroll).set_power(power);
    SpellData(scroll).set_charges(3);
    mage.c->skill_target1 = (unsigned short)target.nr();
    next_roll(roll);
    spell_scroll_kind.use(mage.c, scroll);
    const bool used = SpellData(scroll).charges() == 2;
    scroll->used = USE_EMPTY;
    mage.c->item[0] = 0;
    return used;
}

} // namespace

TEST_CASE("spell scrolls: they cast light, the buffs, curse and stun, and no other spell")
{
    SpellWorld w;
    Fight f;
    const std::set<int> on_reader{SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_MSHIELD}, on_foe{SK_CURSE, SK_STUN};

    f.co->npc_state.master = f.c.nr(); /* so that a good spell stays on it */
    for (int nr = 0; nr < MAXSKILL; nr++) {
        INFO("skill ", nr);
        f.again();
        CHECK(read_scroll(f.mage, nr, {}, 60) == (bool)on_reader.count(nr)); /* nobody is chosen: the reader */
        f.again();
        f.co->npc_state.master = on_foe.count(nr) ? 0 : f.c.nr();
        CHECK(read_scroll(f.mage, nr, f.co, 60) == (on_reader.count(nr) || on_foe.count(nr)));
        CHECK((bool)spell_on(f.co, nr) == (on_reader.count(nr) || on_foe.count(nr)));
    }
}

TEST_CASE("spell scrolls: the scroll's power counts, not the reader's skill, and he pays no mana and is not exhausted")
{
    SpellWorld w;
    Fight f;

    set_skill(f.c, SK_BLESS, 10);
    read_scroll(f.mage, SK_BLESS, {}, 60);
    CHECK(spell_on(f.c, SK_BLESS)->power == 60);
    CHECK(f.mage.mana_spent() == 0);
    CHECK(exhausted_for(f.c) == 0);
}

TEST_CASE("spell scrolls: a curse or stun scroll rolls the focus with its own power; a lost focus uses up a charge")
{
    SpellWorld w;
    Fight f;
    struct {
        int nr, most, visual;
    } rows[] = {{SK_CURSE, 10, SPELL_VISUAL_CURSE_CAST}, {SK_STUN, 12, SPELL_VISUAL_STUN_CAST}};

    f.co->skill[SK_RESIST][ST_TOTAL] = 60;
    for (auto &r : rows) {
        INFO("spell ", r.nr);
        f.again();
        CHECK(read_scroll(f.mage, r.nr, f.co, 60, r.most));
        CHECK(spell_on(f.co, r.nr));
        CHECK(pictures(f.c) == Ints{r.visual});
        f.again();
        CHECK(read_scroll(f.mage, r.nr, f.co, 60, r.most + 1));
        CHECK(f.mage.hear().text == "You lost your focus!\n");
        CHECK(spell_count(f.co) == 0);
        CHECK(pictures(f.c).empty());

        f.again();
        f.co->flags |= CF_IMMORTAL;
        CHECK_FALSE(read_scroll(f.mage, r.nr, f.co, 60));
        CHECK(pictures(f.c).empty());
        f.co->flags &= ~CF_IMMORTAL;
    }
}
