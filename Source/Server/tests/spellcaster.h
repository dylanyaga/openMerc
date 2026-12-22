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
 * What the tests of skills and spells share: a lit blank world, characters
 * who hear what they are told, a die that falls as asked, and the pictures,
 * sounds and spell items a cast leaves. Include after testutil.h and
 * core/server.h.
 */
#ifndef OPENMERC_TESTS_SPELLCASTER_H
#define OPENMERC_TESTS_SPELLCASTER_H

#include <stdlib.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "Common/spell_visuals.h"
#include "core/helper.h"
#include "game/skills/ability.h"
#include "game/skills/spell.h"
#include "game/skills/spell_steps.h"

#include "fixture.h"

/* neither race changes a spell's power, nor the mana a blast costs */
constexpr unsigned PLAIN_KINDRED = KIN_MALE;

/* a blank world, light enough around the arena to see a target, that can make spell items and has no moon */
struct SpellWorld : BlankWorld {
    SpellWorld()
    {
        for (int y = ARENA_Y - 30; y <= ARENA_Y + 30; y++) {
            for (int x = ARENA_X - 30; x <= ARENA_X + 30; x++) {
                world.map[XY2M(x, y)].light = 200;
            }
        }
        define_item_template(IT_BLANK, {.name = "blank", .flags = 0, .sprite = 0});
        globals()->newmoon = globals()->fullmoon = 0;
    }
};

/* the next roll of RANDOM(20) is n: for a cast, whose first roll is the focus roll (it holds up to the chance, at
   most 18) */
inline void next_roll(int n)
{
    for (unsigned seed = 1;; seed++) {
        srandom(seed);
        if (RANDOM(20) == n) {
            srandom(seed);
            return;
        }
    }
}
constexpr int GOOD_ROLL = 0, BAD_ROLL = 19;

/* a skill at this level: known, and its total the same */
inline void set_skill(Character c, int nr, int level)
{
    c->skill[nr][ST_BARE] = c->skill[nr][ST_TOTAL] = (unsigned char)level;
}

struct Heard {
    std::string text;        /* the log lines, each ended by a newline */
    std::vector<int> sounds; /* in order */

    bool has(const std::string &part) const
    {
        return text.find(part) != std::string::npos;
    }
};

/* a character, player or NPC, with a connection: hear() is what he was told and which sounds he heard since the last
   call */
struct Witness {
    Listener ear;
    Character c;

    Witness(Character who, int slot) : ear(slot), c(who)
    {
        ear.attach(c.nr());
        messages(ear);
    }
    Heard hear()
    {
        Heard h;

        for (const merc_Envelope &e : messages(ear)) {
            if (e.which_body == merc_Envelope_log_tag) {
                h.text += e.body.log.text;
                if (!e.body.log.more && !(h.text.size() && h.text.back() == '\n')) {
                    h.text += "\n";
                }
            } else if (e.which_body == merc_Envelope_play_sound_tag) {
                h.sounds.push_back(e.body.play_sound.sample);
            }
        }
        return h;
    }
};

/* someone who can cast (attributes of 50) and has no skills but eyes to see with: the bonus attributes give skills is
   gone too, so a test's skills and resistances are exactly what it sets */
inline CharSpec mage_spec(const char *name, int x = ARENA_X, int y = ARENA_Y)
{
    return {.name = name, .kindred = PLAIN_KINDRED, .attrib = 50, .hp = 500, .end = 500, .mana = 500, .x = x, .y = y};
}
inline Character without_skills(Character c)
{
    for (int k = 0; k < MAXSKILL; k++) {
        set_skill(c, k, 0);
    }
    c->skill[SK_PERCEPT][ST_TOTAL] = 50; /* without any, nothing is light enough to be seen */
    return c;
}
inline Character plain_player(const char *name, int x = ARENA_X, int y = ARENA_Y)
{
    return without_skills(make_player(mage_spec(name, x, y)));
}
/* an NPC of a group of its own, so that it can take a player for an enemy */
inline Character plain_npc(const char *name, int x = ARENA_X, int y = ARENA_Y)
{
    Character c = without_skills(make_npc(mage_spec(name, x, y)));

    c->any.group = 7;
    c->a_mana = 1000 * 1000;
    return c;
}

/* npc has c on its list of enemies */
inline bool is_enemy(Character npc, Character c)
{
    for (int e : npc->npc_state.enemies) {
        if ((e & 0xffff) == c.nr()) {
            return true;
        }
    }
    return false;
}
inline void forget_enemies(Character npc)
{
    npc->attack_cn = 0;
    for (int &e : npc->npc_state.enemies) {
        e = 0;
    }
}

/* c out of everyone's sight while the object lives */
struct OutOfSight {
    Character c;

    explicit OutOfSight(Character who) : c(who)
    {
        c->x += 100;
    }
    ~OutOfSight()
    {
        c->x -= 100;
    }
};

/* a player who casts, in the middle of the arena, with more than enough mana and endurance */
struct Mage : Witness {
    Mage() : Witness(plain_player("Mage"), MAXPLAYER - 1)
    {
        rest();
    }
    void rest() const
    {
        c->a_mana = 1000 * 1000;
        c->a_end = 1000 * 1000;
    }
    /* the points of mana spent since rest() */
    int mana_spent() const
    {
        return (1000 * 1000 - c->a_mana) / 1000;
    }
    int end_spent() const
    {
        return (1000 * 1000 - c->a_end) / 1000;
    }
    /* uses the skill on target (none: no target chosen) with this focus roll, and is told ... */
    Heard cast(int nr, Character target = {}, int roll = GOOD_ROLL)
    {
        c->skill_target1 = (unsigned short)target.nr();
        next_roll(roll);
        c.use_skill(nr);
        return hear();
    }
};

/* the spell of this kind on c (temp = SK_*); none if there is none */
inline Item spell_on(Character c, int temp)
{
    for (auto [slot, it] : c.spells()) {
        if (it->temp == temp) {
            return it;
        }
    }
    return Item();
}

inline int spell_count(Character c)
{
    int n = 0;

    for (auto [slot, it] : c.spells()) {
        (void)it;
        n++;
    }
    return n;
}

/* a spell put on c by hand, in the first free slot */
inline Item put_spell(Character c, int temp, int power = 10, int active = minutes(10), const char *name = "Old Spell")
{
    Item it = Item::create(IT_BLANK);

    REQUIRE(it);
    copy_text(it->name, name);
    it->flags |= IF_SPELL;
    it->temp = (unsigned short)temp;
    it->power = (unsigned)power;
    it->duration = it->active = (unsigned)active;
    it->carried = (unsigned short)c.nr();
    for (int n = 0; n < MAXSPELL; n++) {
        if (!c->spell[n]) {
            c->spell[n] = (unsigned)it.nr();
            return it;
        }
    }
    FAIL("no free spell slot");
    return it;
}

inline void end_spells(Character c)
{
    for (auto [slot, it] : c.spells()) {
        it->used = USE_EMPTY;
        c->spell[slot] = 0;
    }
}

/* all 20 slots taken by spells of kinds of their own and this power */
inline void fill_spells(Character c, int power)
{
    end_spells(c);
    for (int n = 0; n < MAXSPELL; n++) {
        put_spell(c, 1000 + n, power);
    }
}

inline void clear_effects()
{
    for (int n = 0; n < MAXEFFECT; n++) {
        world.effects[n].used = USE_EMPTY;
    }
}

/* the pictures shown on c's tile (SPELL_VISUAL_*) since clear_effects() */
inline std::vector<int> pictures(Character c)
{
    std::vector<int> out;

    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];

        if (fx.used && fx.type == FX_SPELLVISUAL && fx.data[FXD_X] == (unsigned)c->x &&
            fx.data[FXD_Y] == (unsigned)c->y) {
            out.push_back((int)fx.data[FXD_VISUAL]);
        }
    }
    return out;
}

/* the glows on c's tile since clear_effects(): FX_EVILMAGIC, FX_GOODMAGIC, FX_CASTERMAGIC */
inline std::set<int> glows(Character c)
{
    std::set<int> out;

    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];

        if (fx.used && (fx.type == FX_EVILMAGIC || fx.type == FX_GOODMAGIC || fx.type == FX_CASTERMAGIC) &&
            fx.data[FXD_X] == (unsigned)c->x && fx.data[FXD_Y] == (unsigned)c->y) {
            out.insert(fx.type);
        }
    }
    return out;
}

/* how long c is exhausted (0: not at all) */
inline int exhausted_for(Character c)
{
    Item it = spell_on(c, SK_BLAST);

    return it ? (int)it->active : 0;
}

#endif
