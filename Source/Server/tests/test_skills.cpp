/*
 * The abilities (game/skills/ability.h) and the table mapping skill
 * numbers to them (skill_driver.cpp).
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "game/skills/ability.h"
#include "game/skills/spell/spell.h"
#include "game/skills/skill/skill.h"
#include "game/skills/skill/passive/passive_skill.h"
#include "app/game.h"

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

    const int litan = 1344, in = STATS_ITEM1 + 300;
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
        me.skill[SK_DISPEL][5] = 250;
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

TEST_CASE("skills: Repair with money or a build marker in the hand repairs nothing")
{
    /* the hand holds 0x80000000 | amount for money (and 0x40000000 /
       0x20000000 markers in build mode); Repair took that for an item
       number and read far outside the items */
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    world.chars[litan].skill[SK_REPAIR][0] = 10;
    world.chars[litan].skill[SK_REPAIR][5] = 100;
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
    Character c(1344);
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
        world.chars[1344].skill[SK_BLAST][ST_TOTAL] = total;
        CHECK(c.spell_cost(SK_BLAST) == total / 5);
    }
}
