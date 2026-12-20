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
 * The abilities (game/skills/ability.h) and the table mapping skill
 * numbers to them (skill_driver.cpp).
 */
#include "testutil.h"

#include <string.h>

#include <set>
#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "game/skills/ability.h"
#include "game/world/effect_ticker.h"
#include "game/skills/spell.h"
#include "Common/spell_visuals.h"
#include "game/skills/skill.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/kinds.h"

#include "characterize.h"
#include "game/skills/skill_driver.h"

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

TEST_CASE("skills: dispelling one's own spell updates the caster at once")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();

    const int litan = 1352, in = STATS_ITEM1 + 300;
    int m0 = 0; /* a free tile well inside the map, lit */
    for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    for (int y = m0 / MAPX - 3; y <= m0 / MAPX + 3; y++) {
        for (int x = m0 % MAPX - 3; x <= m0 % MAPX + 3; x++) {
            world.map[x + y * MAPX].light = 200;
        }
    }
    stand(litan, m0 % MAPX, m0 / MAPX);
    Rng r(1);
    craft_item(in, r, SK_BLESS, IF_SPELL);
    world.items[in].power = 1;
    world.items[in].carried = litan;
    const struct character saved = world.chars[litan];

    bool removed = false;
    for (int tries = 0; tries < 50 && !removed; tries++) { /* a cast fails one time in 20 */
        world.chars[litan] = saved;
        struct character &me = world.chars[litan];
        memset(me.spell, 0, sizeof(me.spell));
        me.spell[0] = in;
        me.skill[SK_DISPEL][0] = 100;
        me.skill[SK_DISPEL][ST_TOTAL] = 250;
        me.a_mana = 200 * 1000;
        me.skill_target1 = 0;
        me.flags &= ~CF_UPDATE;
        world.chars[0].flags &= ~CF_UPDATE;
        world.items[in].used = USE_ACTIVE;

        Character(litan).use_skill(SK_DISPEL);
        removed = world.items[in].used == USE_EMPTY; /* the exhaustion spell then takes its slot */
    }
    REQUIRE(removed);
    bool caster_updated = world.chars[litan].flags & CF_UPDATE;
    bool nobody_updated = world.chars[0].flags & CF_UPDATE;
    CHECK(caster_updated);
    CHECK_FALSE(nobody_updated);
    for (int n = 0; n < 20; n++) {
        CHECK(v(world.chars[litan].spell[n]) != in);
    }
}

TEST_CASE("skills: Protect, Bless and Enhance each show their own picture on the target's tile")
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    ensure_see_map();

    const int litan = 1352;
    int m0 = 0; /* a free tile well inside the map */
    for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    stand(litan, m0 % MAPX, m0 / MAPX);
    const struct character saved = world.chars[litan];

    for (int skill : {SK_BLESS, SK_PROTECT, SK_ENHANCE}) {
        INFO("spell ", skill);
        bool cast = false;
        for (int tries = 0; tries < 50 && !cast; tries++) { /* a cast fails one time in 20 */
            world.chars[litan] = saved;
            struct character &me = world.chars[litan];
            memset(me.spell, 0, sizeof(me.spell));
            me.skill[skill][0] = 100;
            me.skill[skill][ST_TOTAL] = 100;
            me.a_mana = 200 * 1000;
            me.skill_target1 = 0;
            world.map[m0].flags &= ~MF_GFX_SPELL;
            for (int n = 0; n < MAXEFFECT; n++) {
                world.effects[n].used = USE_EMPTY;
            }
            Character(litan).use_skill(skill);
            for (int n = 0; n < MAXEFFECT; n++) {
                if (world.effects[n].used == USE_ACTIVE && world.effects[n].type == FX_GOODMAGIC) {
                    cast = true;
                }
            }
        }
        REQUIRE(cast);
        game().effect_ticker.tick();
        const unsigned long long shown = (world.map[m0].flags & MF_GFX_SPELL) / MF_GFX_SPELL1;
        CHECK(shown == (skill == SK_PROTECT ? 1u : skill == SK_BLESS ? 2u : 3u));
        /* the plain glow is there as before */
        CHECK((world.map[m0].flags & MF_GFX_GMAGIC) != 0);
    }
}

TEST_CASE("skills: Curse, Stun and Blast each show their own picture on the target's tile")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    srandom(23);

    /* a god (may_attack never refuses) with an NPC next to him, as in the scroll test */
    Character c(1);
    Character foe(0);
    for (int cn : chars_where(is_npc, 400)) {
        if (!(world.chars[cn].flags & CF_IMMORTAL)) {
            foe = Character(cn);
            break;
        }
    }
    REQUIRE(foe);
    c->flags |= CF_GOD;
    c->used = USE_ACTIVE;
    REQUIRE(c.place_near(foe->x, foe->y));
    foe->skill[SK_RESIST][ST_TOTAL] = 0;
    foe->skill[SK_IMMUN][ST_TOTAL] = 0;
    const struct character caster = world.chars[c.nr()], other = world.chars[foe.nr()];
    const int m_foe = foe->x + foe->y * MAPX;

    const struct {
        int skill, kind, caster_kind;
    } spells[] = {{SK_CURSE, SPELL_VISUAL_CURSE, SPELL_VISUAL_CURSE_CAST},
                  {SK_STUN, SPELL_VISUAL_STUN, SPELL_VISUAL_STUN_CAST},
                  {SK_BLAST, SPELL_VISUAL_BLAST, SPELL_VISUAL_BLAST_CAST}};
    capture_stderr([&] {
        for (auto &sp : spells) {
            INFO("spell ", sp.skill);
            bool cast = false;
            for (int tries = 0; tries < 400 && !cast; tries++) { /* a cast can fail or be resisted */
                world.chars[c.nr()] = caster;
                world.chars[foe.nr()] = other;
                world.chars[c.nr()].skill[sp.skill][ST_TOTAL] = 100;
                world.chars[c.nr()].a_mana = 500 * 1000;
                world.chars[c.nr()].skill_target1 = foe.nr();
                world.chars[foe.nr()].hp[ST_TOTAL] = 30000; /* Blast does not kill it */
                world.chars[foe.nr()].a_hp = 30000 * 1000;
                for (auto [slot, it] : foe.spells()) {
                    it->used = USE_EMPTY;
                }
                world.map[m_foe].flags &= ~(MF_GFX_SPELL | MF_GFX_EMAGIC);
                world.map[caster.x + caster.y * MAPX].flags &= ~MF_GFX_SPELL;
                for (int n = 0; n < MAXEFFECT; n++) {
                    world.effects[n].used = USE_EMPTY;
                }
                ability(sp.skill)->use(c);
                for (int n = 0; n < MAXEFFECT; n++) {
                    if (world.effects[n].used == USE_ACTIVE && world.effects[n].type == FX_EVILMAGIC) {
                        cast = true;
                    }
                }
            }
            REQUIRE(cast);
            game().effect_ticker.tick();
            CHECK((world.map[m_foe].flags & MF_GFX_SPELL) / MF_GFX_SPELL1 == (unsigned long long)sp.kind);
            CHECK((world.map[m_foe].flags & MF_GFX_EMAGIC) != 0); /* and the plain red glow is there as before */
            const int m_c = world.chars[c.nr()].x + world.chars[c.nr()].y * MAPX;
            CHECK((world.map[m_c].flags & MF_GFX_SPELL) / MF_GFX_SPELL1 == (unsigned long long)sp.caster_kind);
        }

        /* a Blast that kills leaves its picture on the spot, as a kind of its own */
        bool killed = false;
        for (int tries = 0; tries < 400 && !killed; tries++) {
            world.chars[c.nr()] = caster;
            world.chars[foe.nr()] = other;
            world.chars[c.nr()].skill[SK_BLAST][ST_TOTAL] = 100;
            world.chars[c.nr()].a_mana = 500 * 1000;
            world.chars[c.nr()].skill_target1 = foe.nr();
            world.chars[foe.nr()].a_hp = 1000;
            world.map[m_foe].flags &= ~MF_GFX_SPELL;
            for (int n = 0; n < MAXEFFECT; n++) {
                world.effects[n].used = USE_EMPTY;
            }
            ability(SK_BLAST)->use(c);
            for (int n = 0; n < MAXEFFECT; n++) {
                killed = killed || (world.effects[n].used == USE_ACTIVE && world.effects[n].type == FX_DEATHMIST);
            }
        }
        REQUIRE(killed);
        game().effect_ticker.tick();
        CHECK((world.map[m_foe].flags & MF_GFX_SPELL) / MF_GFX_SPELL1 == SPELL_VISUAL_BLAST_KILL);
    });
}

TEST_CASE("skills: Repair with money or a build marker in the hand repairs nothing")
{
    /* the hand holds 0x80000000 | amount for money (and 0x40000000 /
       0x20000000 markers in build mode); Repair took that for an item
       number and read far outside the items */
    OpenWorld w;
    const int litan = 1352;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    world.chars[litan].skill[SK_REPAIR][0] = 10;
    world.chars[litan].skill[SK_REPAIR][ST_TOTAL] = 100;
    world.chars[litan].a_end = 100 * 1000;
    const struct character before = world.chars[litan];

    for (unsigned hand : {0x80000000u | 500, 0x80000000u, 0x40000000u | 1, 0x20000000u | 16430}) {
        world.chars[litan].citem = hand;
        Character(litan).use_skill(SK_REPAIR);
        CHECK(ear.text().find("Repair. Repair what?") != std::string::npos);
        CHECK(v(world.chars[litan].citem) == hand);
        CHECK(v(world.chars[litan].a_end) == v(before.a_end));
    }
}

TEST_CASE("skills: the mana an NPC expects each spell to cost")
{
    /* what NPC brains weigh before trying a spell (try_spell, can_spell,
       help_friend's bless budget): each spell's own cost (Identify was 50
       and Dispel none here until each spell said its cost once; no NPC
       casts either); Blast goes by the caster's skill */
    OpenWorld w;
    Character c(1352);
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
        world.chars[1352].skill[SK_BLAST][ST_TOTAL] = total;
        CHECK(c.spell_cost(SK_BLAST) == total / 5);
    }
}

TEST_CASE("skills: a spell scroll casts light, the buffs, curse and stun, and no other spell")
{
    OpenWorld w;
    Digest d;
    game().item_pool.init();
    ensure_see_map();
    srandom(19);

    /* a god, so may_attack never refuses the enemy; an NPC next to him */
    Character c(1);
    Character foe(0);
    for (int cn : chars_where(is_npc, 400)) {
        if (!(world.chars[cn].flags & CF_IMMORTAL)) {
            foe = Character(cn);
            break;
        }
    }
    REQUIRE(foe);
    c->flags |= CF_GOD;
    c->used = USE_ACTIVE;
    REQUIRE(c.place_near(foe->x, foe->y));
    /* Resist as high as the scroll's power: the focus rolls' die then decides */
    foe->skill[SK_RESIST][ST_TOTAL] = 60;
    const struct character caster = world.chars[c.nr()], other = world.chars[foe.nr()];

    std::set<int> used_on_self, used_on_foe;
    capture_stderr([&] {
        for (int nr = 0; nr < MAXSKILL; nr++) {
            for (bool at_foe : {false, true}) {
                /* many rounds for the two with a focus roll */
                for (int round = 0; round < (nr == SK_CURSE || nr == SK_STUN ? 200 : 4); round++) {
                    world.chars[c.nr()] = caster;
                    world.chars[foe.nr()] = other;
                    c->skill_target1 = at_foe ? foe.nr() : 0;
                    Item scroll = Item::create(1);
                    REQUIRE(scroll);
                    SpellData(scroll).set_spell(nr);
                    SpellData(scroll).set_power(60);
                    SpellData(scroll).set_charges(3);
                    d.add(spell_scroll_kind.use(c, scroll));
                    d.add(SpellData(scroll).charges());
                    if (SpellData(scroll).charges() < 3) {
                        (at_foe ? used_on_foe : used_on_self).insert(nr);
                    }
                    for (Character who : {c, foe}) {
                        fold_char(d, who.nr());
                        for (auto [slot, it] : who.spells()) {
                            fold_bytes(d, &world.items[it.nr()], sizeof(struct item));
                            it->used = USE_EMPTY;
                        }
                    }
                    scroll->used = USE_EMPTY;
                }
            }
        }
    });
    const std::set<int> buffs{SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_MSHIELD};
    for (int nr : buffs) {
        INFO("spell ", nr);
        CHECK(used_on_self.count(nr) == 1);
    }
    for (int nr : {SK_CURSE, SK_STUN}) {
        INFO("spell ", nr);
        CHECK(used_on_foe.count(nr) == 1);
    }
    std::set<int> all = used_on_self;
    all.insert(used_on_foe.begin(), used_on_foe.end());
    CHECK(all == std::set<int>{SK_LIGHT, SK_PROTECT, SK_ENHANCE, SK_BLESS, SK_MSHIELD, SK_CURSE, SK_STUN});
    CHECK(d.h == 17736584453416422072ULL);
}

TEST_CASE("skills: an NPC marks its target with the queued spell's own bit")
{
    OpenWorld w;
    game().item_pool.init();
    const std::vector<int> npcs = chars_where(is_npc, 2);
    Character npc(npcs.at(0)), target(npcs.at(1));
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
    npc->flags &= ~(unsigned long long)CF_NOMAGIC;
    npc->a_mana = 1000000;
    target->flags &= ~(unsigned long long)(CF_STONED | CF_BODY);
    target->armor = 0;
    target->skill[SK_RESIST][ST_TOTAL] = 1;
    for (auto [slot, it] : npc.spells()) {
        it->used = USE_EMPTY;
        npc->spell[slot] = 0;
    }
    for (auto [slot, it] : target.spells()) {
        it->used = USE_EMPTY;
        target->spell[slot] = 0;
    }
    capture_stderr([&] {
        for (auto s : spells) {
            INFO("spell ", s.nr);
            npc->skill[s.nr][ST_BARE] = 100;
            npc->skill[s.nr][ST_TOTAL] = 100;
            target->any.queued_spells = 0;
            CHECK(npc.as_npc().try_spell(target, s.nr) == 1);
            CHECK((unsigned)target->any.queued_spells == s.bit);
        }
    });
}

TEST_CASE("skills: a warcry reaches 10 tiles in every direction, not 11, and doesn't count the warcrier")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map(); /* those frightened look for the one who cried */

    /* the warcrier and the creatures around it: NPCs he may frighten */
    std::vector<int> npcs;
    for (int cn = first_npc(); cn < MAXCHARS && npcs.size() < 13; cn++) {
        const struct character &c = world.chars[cn];
        if (c.used == USE_ACTIVE && !(c.flags & (CF_PLAYER | CF_BODY | CF_IMMORTAL))) {
            npcs.push_back(cn);
        }
    }
    REQUIRE(npcs.size() == 13);
    npcs[0] = 1352; /* Tomtane warcries: a player, so he is told how many he affected */
    const int offsets[][2] = {{10, 0},   {-10, 0},  {0, 10}, {0, -10}, {10, 10}, {-10, -10},
                              {10, -10}, {-10, 10}, {11, 0}, {-11, 0}, {0, 11},  {0, -11}};
    auto all_free = [&](int m) {
        if (!free_tile(m)) {
            return false;
        }
        for (auto &o : offsets) {
            if (!free_tile(m + o[0] + o[1] * MAPX)) {
                return false;
            }
        }
        return true;
    };
    int m0 = 0;
    for (int m = 80 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 80 && m % MAPX < MAPX - 80 && all_free(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    for (int cn : npcs) { /* off their own tiles */
        int m = world.chars[cn].x + world.chars[cn].y * MAPX;
        if (world.map[m].ch == (unsigned)cn) {
            world.map[m].ch = 0;
        }
    }
    const int caster = npcs[0];
    struct character &c = world.chars[caster];
    stand_on(caster, m0);
    c.skill[SK_WARCRY][ST_TOTAL] = 200;
    c.a_end = 1000 * 1000;
    c.attack_cn = 0;
    for (int n = 0; n < GROUP_MEMBERS; n++) {
        c.player.group_members[n] = 0; /* nobody grouped with it */
    }
    for (int i = 0; i < 12; i++) {
        int co = npcs[i + 1];
        stand_on(co, m0 + offsets[i][0] + offsets[i][1] * MAPX);
        REQUIRE(v(world.chars[co].x) == v(c.x) + offsets[i][0]);
        REQUIRE(v(world.chars[co].y) == v(c.y) + offsets[i][1]);
        world.chars[co].alignment = 0;
        world.chars[co].skill[SK_RESIST][ST_TOTAL] = 0;
        world.chars[co].flags &= ~CF_IMMORTAL;
        memset(world.chars[co].spell, 0, sizeof(world.chars[co].spell));
    }

    Listener ear(MAXPLAYER - 1);
    ear.attach(caster);
    ear.c.state = LoginState::normal;
    ability(SK_WARCRY)->use(Character(caster));
    std::string said = ear.text();
    std::erase(said, '\0');
    /* the 8 within 10 tiles, of the 8 in range: those 11 away aren't counted, nor the warcrier himself */
    CHECK(said.find("You cry out loud and clear. You affected 8 of 8 creatures in range.\n") != std::string::npos);
    CHECK(said.find("You hear Tomtane's warcry.") == std::string::npos);

    for (int i = 0; i < 12; i++) {
        INFO("offset ", offsets[i][0], ",", offsets[i][1]);
        bool stunned = false, afraid = false;
        for (auto [slot, it] : Character(npcs[i + 1]).spells()) {
            if (it->temp == SK_WARCRY_STUN) {
                stunned = true;
                CHECK(std::string(it->name) == "Warcry Stun");
            }
            if (it->temp == SK_WARCRY_FEAR) {
                afraid = true;
                CHECK(std::string(it->name) == "Warcry Fear");
            }
        }
        bool in_range = abs(offsets[i][0]) <= 10 && abs(offsets[i][1]) <= 10;
        CHECK(stunned == in_range);
        CHECK(afraid == in_range);
    }
}

TEST_CASE("skills: a warcry at the map's edge reaches the last row and column inside it")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map(); /* those frightened look for the one who cried */

    std::vector<int> npcs;
    for (int cn = first_npc(); cn < MAXCHARS && npcs.size() < 2; cn++) {
        const struct character &c = world.chars[cn];
        if (c.used == USE_ACTIVE && !(c.flags & (CF_PLAYER | CF_BODY | CF_IMMORTAL))) {
            npcs.push_back(cn);
        }
    }
    REQUIRE(npcs.size() == 2);
    const int caster = npcs[0], target = npcs[1];
    /* (caster, target): the target on the map's first or last row or column
       inside the edge, 4 tiles away; the caster 1 past it, to be within 10 */
    const int spots[][4] = {
            {5, 300, 1, 300}, {MAPX - 6, 300, MAPX - 2, 300}, {300, 5, 300, 1}, {300, MAPY - 6, 300, MAPY - 2}};
    for (auto &s : spots) {
        INFO("caster ", s[0], ",", s[1], " target ", s[2], ",", s[3]);
        for (int cn : {caster, target}) {
            int m = world.chars[cn].x + world.chars[cn].y * MAPX;
            if (world.map[m].ch == (unsigned)cn) {
                world.map[m].ch = 0;
            }
        }
        for (int k : {0, 2}) {
            int m = s[k] + s[k + 1] * MAPX;
            world.map[m].flags &= ~(MF_MOVEBLOCK | MF_NOFIGHT);
            world.map[m].ch = world.map[m].to_ch = 0;
        }
        stand_on(caster, s[0] + s[1] * MAPX);
        stand_on(target, s[2] + s[3] * MAPX);
        REQUIRE(v(world.chars[target].x) == (unsigned)s[2]);
        REQUIRE(v(world.chars[target].y) == (unsigned)s[3]);
        struct character &c = world.chars[caster];
        c.skill[SK_WARCRY][ST_TOTAL] = 200;
        c.a_end = 1000 * 1000;
        c.attack_cn = 0;
        for (int n = 0; n < GROUP_MEMBERS; n++) {
            c.player.group_members[n] = 0;
        }
        world.chars[target].alignment = 0;
        world.chars[target].skill[SK_RESIST][ST_TOTAL] = 0;
        memset(world.chars[target].spell, 0, sizeof(world.chars[target].spell));

        ability(SK_WARCRY)->use(Character(caster));

        bool stunned = false;
        for (auto [slot, it] : Character(target).spells()) {
            stunned |= it->temp == SK_WARCRY_STUN;
        }
        CHECK(stunned);
    }
}
