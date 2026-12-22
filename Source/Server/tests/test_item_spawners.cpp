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
 * What calls up creatures (items/kinds/spawn.cpp): spawners, skulls, graves,
 * the green crystal of the random dungeon, prisoners and the statuettes,
 * each by what it makes and when, on a blank world.
 */
#include "testutil.h"

#include <set>
#include <string>

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int MONSTER = FIXTURE_CHAR_TEMPLATE - 1; /* what the spawners call up */
const int SPARE = FIXTURE_CHAR_TEMPLATE - 2;

std::string all_told(Listener &l)
{
    std::string all;

    for (const std::string &line : told(l)) {
        all += line;
    }
    return all;
}

int effects_of(int type)
{
    int n = 0;

    for (int i = 1; i < MAXEFFECT; i++) {
        n += Effect(i)->used != USE_EMPTY && Effect(i)->type == type;
    }
    return n;
}

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

/* how many live creatures were made from this template */
int made_from(int temp)
{
    int n = 0;

    for (Character c : Character::all()) {
        n += c->used == USE_ACTIVE && c->temp == temp;
    }
    return n;
}

Item spot(int driver, int x = ARENA_X + 3, int y = ARENA_Y)
{
    return make_item({.name = "spawner", .flags = IF_USE | IF_USESPECIAL, .driver = driver, .x = x, .y = y});
}

void define_monster(int temp, const char *name = "Monster")
{
    define_char_template(temp, {.name = name, .x = 700, .y = 700});
}

} // namespace

TEST_CASE("spawners: the choices are the templates in use among the slots, nests only the first three slots")
{
    BlankWorld w;

    define_monster(MONSTER);
    Item grave = spot(IDR_GRAVE);

    CHECK(chosen_spawn_template(grave) == 0);
    grave->data[IDD_CHOICE1ST] = 0;
    grave->data[IDD_CHOICE1ST + 1] = MAXTCHARS + 5; /* outside the table */
    grave->data[IDD_CHOICE1ST + 2] = SPARE;         /* unused template */
    CHECK(chosen_spawn_template(grave) == 0);
    grave->data[IDD_CHOICE1ST + 3] = MONSTER;
    CHECK(chosen_spawn_template(grave) == MONSTER);

    /* the last slot counts for a grave but not for a nest */
    grave->data[IDD_CHOICE1ST + 3] = 0;
    grave->data[IDD_CHOICE_LAST] = MONSTER;
    CHECK(chosen_spawn_template(grave) == MONSTER);
    Item web = spot(IDR_SPIDERWEB, ARENA_X + 5);

    web->data[IDD_CHOICE_LAST] = MONSTER;
    CHECK(chosen_spawn_template(web) == 0);
    web->data[IDD_NEST_CHOICE_LAST] = MONSTER;
    CHECK(chosen_spawn_template(web) == MONSTER);

    /* several are drawn from */
    define_monster(SPARE, "Spare");
    grave->data[IDD_CHOICE1ST] = SPARE;
    std::set<int> seen;

    for (int n = 0; n < 60; n++) {
        seen.insert(chosen_spawn_template(grave));
    }
    CHECK(seen.count(SPARE) == 1);
    CHECK(seen.count(MONSTER) == 1);
    CHECK(seen.size() == 2u);
}

TEST_CASE("spawners: a switched-on one does nothing; one with a template sets a respawn timer for it")
{
    BlankWorld w;
    Character c = make_player({});

    define_char_template(MONSTER, {.name = "Monster"});
    CharTemplate(MONSTER)->x = 710;
    CharTemplate(MONSTER)->y = 720;
    Item it = spot(IDR_SPAWN);

    SpawnData(it).set_template_nr(MONSTER);
    it->active = 1;
    CHECK(use(c, it) == 0);
    CHECK(effects_of(FX_RESPAWNTIMER) == 0);
    it->active = 0;
    CHECK(use(c, it) == 1);
    REQUIRE(effects_of(FX_RESPAWNTIMER) == 1);
    for (int i = 1; i < MAXEFFECT; i++) {
        if (Effect(i)->used != USE_EMPTY && Effect(i)->type == FX_RESPAWNTIMER) {
            CHECK(Effect(i)->data[0] == 710u);
            CHECK(Effect(i)->data[1] == 720u);
            CHECK(Effect(i)->data[2] == (unsigned)MONSTER);
        }
    }

    /* none named: it is used, nothing is timed */
    SpawnData(it).set_template_nr(0);
    CHECK(use(c, it) == 1);
    CHECK(effects_of(FX_RESPAWNTIMER) == 1);
}

TEST_CASE("spawners: one that needs an item takes it from the hand, and nothing else will do")
{
    BlankWorld w;
    Character c = make_player({});
    const int needed = FIXTURE_ITEM_TEMPLATE - 1;

    define_item_template(needed, {.name = "key", .flags = IF_TAKE});
    define_monster(MONSTER);
    Item it = spot(IDR_SPAWN);

    SpawnData(it).set_template_nr(MONSTER);
    SpawnData(it).set_needs(needed);
    CHECK(use(c, it) == 0); /* empty hand */
    Item wrong = carry_item(c, Carried::hand, 0, {.name = "wrong"});

    CHECK(use(c, it) == 0);
    CHECK(wrong->used == USE_ACTIVE);
    c.hand().clear();
    Item key = Item::create(needed);

    key->carried = (unsigned)c.nr();
    c.hand().hold(key);
    CHECK(use(c, it) == 1);
    CHECK(key->used == USE_EMPTY);
    CHECK(c.hand().empty());
    CHECK(effects_of(FX_RESPAWNTIMER) == 1);

    /* the item does not matter when nobody uses it (the ticker's own use) */
    CHECK(use(Character(), it) == 1);
}

TEST_CASE("skulls: they call up their creature beside them, until the group is as large as they allow")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(MONSTER);
    Item skull = spot(IDR_SKULL);

    SkullData(skull).set_group(7);
    SkullData(skull).set_template_nr(MONSTER);
    SkullData(skull).set_max(1);
    for (int n = 0; n < 2; n++) {
        INFO(n);
        CHECK(use(c, skull) == 1);
        CHECK(made_from(MONSTER) == n + 1);
        for (Character m : Character::all()) {
            if (m->used == USE_ACTIVE && m->temp == MONSTER) {
                m->any.group = 7; /* the template's own group stands for what the skull's group counts */
            }
        }
    }
    /* now three are in group 7: more than the one it allows */
    CHECK(use(c, skull) == 0);
    CHECK(made_from(MONSTER) == 2);
}

TEST_CASE("skulls: they wait until every wall they depend on stands, as the fast kind")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(MONSTER);
    Item skull = spot(IDR_SKULL);
    const int wall_x = ARENA_X + 8, wall_y = ARENA_Y + 8;

    SkullData(skull).set_group(7);
    SkullData(skull).set_template_nr(MONSTER);
    SkullData(skull).set_max(5);
    SkullData(skull).set_wall(0, wall_x + wall_y * MAPX);

    CHECK(use(c, skull) == 0); /* no wall at all */
    Item wrong = make_item({.name = "wall", .x = wall_x, .y = wall_y});

    CHECK(use(c, skull) == 0); /* an item that is not a fast wall */
    CHECK(made_from(MONSTER) == 0);
    wrong->driver = IDR_MINEWALLFAST;
    CHECK(use(c, skull) == 1);
    CHECK(made_from(MONSTER) == 1);
}

TEST_CASE("graves: one raises the undead, or a creature of its choice, beside it, remembers it and raises no other "
          "while it lives")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(CT_UNDEAD, "Undead");
    define_monster(MONSTER, "Chosen");
    Item grave = spot(IDR_GRAVE);

    CHECK(use(c, grave) == 1);
    CHECK(made_from(CT_UNDEAD) == 1);
    const int first = (int)GraveData(grave).spawned();

    REQUIRE(first != 0);
    CHECK(Character(first)->npc_state.spawned_by == grave.nr());

    CHECK(use(c, grave) == 1);
    CHECK(made_from(CT_UNDEAD) == 1);
    CHECK(GraveData(grave).spawned() == (unsigned)first);

    /* when it is dead, the next is made from the choice */
    Character(first)->flags |= CF_BODY;
    grave->data[IDD_CHOICE1ST] = MONSTER;
    CHECK(use(c, grave) == 1);
    CHECK(made_from(MONSTER) == 1);
    CHECK(GraveData(grave).spawned() != (unsigned)first);
}

TEST_CASE("graves: a creature of another origin sitting in the remembered slot does not stop a new one")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(CT_UNDEAD, "Undead");
    Item grave = spot(IDR_GRAVE);
    Character stranger = make_npc({.name = "Stranger", .x = ARENA_X + 9});

    GraveData(grave).set_spawned(stranger.nr());
    CHECK(use(c, grave) == 1);
    CHECK(made_from(CT_UNDEAD) == 1);
    CHECK(GraveData(grave).spawned() != (unsigned)stranger.nr());
}

TEST_CASE("prisoners: using one makes its creature beside it and names the user as the one it was made by")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(MONSTER);
    Item prisoner = spot(IDR_PRISONER);

    PrisonerData(prisoner).set_template_nr(MONSTER);
    prisoner->active = 1;
    CHECK(use(c, prisoner) == 0);
    prisoner->active = 0;
    CHECK(use(c, prisoner) == 1);
    CHECK(made_from(MONSTER) == 1);
    for (Character m : Character::all()) {
        if (m->used == USE_ACTIVE && m->temp == MONSTER) {
            CHECK(m->npc_state.spawned_by == c.nr());
            CHECK(abs(m->x - prisoner->x) <= 3);
            CHECK(abs(m->y - prisoner->y) <= 3);
        }
    }
}

TEST_CASE("statuettes: a carried one calls up a guard that follows its owner for fifteen minutes, and is used up")
{
    struct Row {
        int driver, temp;
    };
    const Row rows[] = {{IDR_GARGOYLE, CT_STATUE_GARGOYLE}, {IDR_GROLM, CT_STATUE_GROLM}};

    for (const Row &r : rows) {
        BlankWorld w;
        Character c = make_player({});

        define_monster(r.temp, "Guard");
        Item statue = carry_item(c, Carried::pack, 4, {.name = "statuette", .driver = r.driver});

        INFO(r.driver);
        CHECK(use(c, statue) == 1);
        CHECK(statue->used == USE_EMPTY);
        CHECK(c->item[4] == 0);
        CHECK(made_from(r.temp) == 1);
        for (Character m : Character::all()) {
            if (m->used == USE_ACTIVE && m->temp == r.temp) {
                CHECK(m->any.group == 65536 + c.nr());
                CHECK(m->npc.help_group == 65536 + c.nr());
                CHECK(m->npc_state.master == c.nr());
                CHECK(m->npc_state.follow_target == c.nr());
                CHECK(m->npc.die_at == globals()->ticker + minutes(15));
            }
        }
    }
}

TEST_CASE("statuettes: one lying on the ground does nothing")
{
    BlankWorld w;
    Character c = make_player({});

    define_monster(CT_STATUE_GARGOYLE, "Guard");
    Item statue = spot(IDR_GARGOYLE);

    CHECK(use(c, statue) == 0);
    CHECK(statue->used == USE_ACTIVE);
    CHECK(made_from(CT_STATUE_GARGOYLE) == 0);
}

/* ---- the crystal of the random dungeon ---- */

namespace {

/* the creature the crystal makes: attributes that can reach the top, so the base sets them */
void define_dungeon_monster()
{
    for (int t : {IT_TITANIUM_HELMET, IT_TITANIUM_ARMOR, IT_TITANIUM_SLEEVES, IT_TITANIUM_LEGGINGS, IT_TITANIUM_BOOTS,
                  IT_TITANIUM_CLOAK, IT_CLOTH_HELMET, IT_CLOTH_ARMOR, IT_CLOTH_SLEEVES, IT_CLOTH_LEGGINGS,
                  IT_CLOTH_BOOTS, IT_CLOTH_CLOAK, IT_TITANIUM_TWOHANDER}) {
        define_item_template(t, {.name = "gear", .flags = IF_TAKE});
    }
    define_char_template(MONSTER, {.name = "Dungeon monster", .x = 700, .y = 700});
    for (int a = 0; a < MAXATTRIB; a++) {
        CharTemplate(MONSTER)->attrib[a][ST_MAX] = 100;
        CharTemplate(MONSTER)->attrib[a][ST_DIFFICULTY] = 3;
    }
    for (int s = 0; s < MAXSKILL; s++) {
        CharTemplate(MONSTER)->skill[s][ST_MAX] = 100;
        CharTemplate(MONSTER)->skill[s][ST_DIFFICULTY] = 3;
    }
    CharTemplate(MONSTER)->hp[ST_MAX] = 200;
    CharTemplate(MONSTER)->end[ST_MAX] = 200;
    CharTemplate(MONSTER)->mana[ST_MAX] = 200;
}

Item crystal(int group, int count)
{
    Item it = spot(IDR_CRYSTAL);

    CrystalData(it).set_group(group);
    CrystalData(it).set_count(count);
    it->data[IDD_CHOICE1ST] = MONSTER;
    return it;
}

/* a live member of the group made at this base */
void member(int group, int base, int k)
{
    Character m = make_npc({.name = "Member", .x = ARENA_X + 20 + k, .y = ARENA_Y + 20});

    m->any.group = group;
    m->npc_state.spawned_by = base;
}

Character newest(int group, int not_this)
{
    Character found;

    for (Character c : Character::all()) {
        if (c->used == USE_ACTIVE && c->temp == MONSTER && c->any.group == group && c.nr() != not_this) {
            found = c;
        }
    }
    return found;
}

} // namespace

TEST_CASE("crystals: with the wanted number of creatures alive nothing is made, and a missing one is made beside it")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 1);

    member(9, 0, 0);
    CHECK(use(c, cr) == 1);
    CHECK(made_from(MONSTER) == 0);

    CrystalData(cr).set_count(2);
    CHECK(use(c, cr) == 1); /* one missing: made, and that is all that was wanted */
    CHECK(made_from(MONSTER) == 1);
}

TEST_CASE("crystals: one that finds many missing makes several at a time and says it is not finished")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 10);

    /* legacy: the round goes on while more than four are missing and fewer than four rounds were added, so the
       first use makes five (the check of the fifth is made before the count is looked at) */
    CHECK(use(c, cr) == 0);
    CHECK(made_from(MONSTER) == 5);
    CHECK(use(c, cr) == 0); /* five missing: one more round, then four are left */
    CHECK(made_from(MONSTER) == 7);
    CHECK(use(c, cr) == 1); /* three missing: one made, and no second round */
    CHECK(made_from(MONSTER) == 8);
}

TEST_CASE("crystals: what is made comes with its sayings, its walk and its experience, gold and mana by its base")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 1);

    CHECK(use(c, cr) == 1);
    Character m = newest(9, c.nr());

    REQUIRE(m);
    CHECK(m->any.group == 9);
    CHECK(m->npc.random_walk == 18 * 20);
    CHECK(m->npc.make_light == 1);
    CHECK(m->npc.death_talk == 33);
    CHECK(std::string(m->npc.say_kill) == "Yes! Die, %s!");
    CHECK(std::string(m->npc.say_enemy) == "Yahoo! An enemy! Prepare to die, %s!");
    CHECK(std::string(m->npc.say_death) == "Thank you %s! Everything is better than being here.");
    CHECK(m->goto_x >= 128);
    CHECK(m->goto_x < 192);
    CHECK(m->goto_y >= 64);
    CHECK(m->goto_y < 128);
    const int base = m->npc_state.spawned_by;

    CHECK(base >= 0);
    CHECK(base < 5); /* nothing alive yet: the lowest base */
    CHECK(m->gold == (unsigned)(base * base + 1));
    CHECK(m->a_hp == 999999);
    CHECK(m->a_end == 999999);
    CHECK(m->alignment <= 0);
    CHECK(m->alignment > -7500);
    CHECK(m->points_tot > 0u);
    CHECK(m->hp[ST_BARE] >= 50);
}

TEST_CASE("crystals: the base is the least populated tens-band of the group, so the dungeon fills evenly")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 19);

    for (int k = 0; k < 18; k++) {
        member(9, k * 5, k); /* the bands 0..17 each hold one; the 18th and 19th are empty */
    }
    CHECK(use(c, cr) == 1);
    Character m = newest(9, c.nr());

    REQUIRE(m);
    CHECK(m->npc_state.spawned_by >= 90);
    CHECK(m->npc_state.spawned_by < 95);
    /* strong enough for the best armour and weapons */
    CHECK(m->worn[WN_HEAD] != 0u);
    CHECK(Item(m->worn[WN_HEAD])->temp == IT_TITANIUM_HELMET);
    CHECK(Item(m->worn[WN_BODY])->temp == IT_TITANIUM_ARMOR);
    CHECK(Item(m->worn[WN_CLOAK])->temp == IT_TITANIUM_CLOAK);
    CHECK(Item(m->worn[WN_RHAND])->temp == IT_TITANIUM_TWOHANDER);
}

TEST_CASE("crystals: a weak creature wears cloth and wields the bronze dagger at most")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 1);

    CHECK(use(c, cr) == 1);
    Character m = newest(9, c.nr());

    REQUIRE(m);
    CHECK(m->npc_state.spawned_by < 5);
    CHECK(Item(m->worn[WN_BODY])->temp == IT_CLOTH_ARMOR);
    CHECK(Item(m->worn[WN_HEAD])->temp == IT_CLOTH_HELMET);
}

namespace {

/* nowhere to stand for a long way around (x, y), and not on the tile itself unless centre is false */
void wall_in(int x, int y, bool centre = true)
{
    for (int dy = -25; dy <= 25; dy++) {
        for (int dx = -25; dx <= 25; dx++) {
            if (centre || dx || dy) {
                Tile::at(x + dx, y + dy)->flags |= MF_MOVEBLOCK;
            }
        }
    }
}

} // namespace

TEST_CASE("spawners: a creature that cannot be placed is thrown away, whoever made it")
{
    BlankWorld w;
    Character c = make_player({.x = ARENA_X + 40, .y = ARENA_Y + 40});

    define_monster(MONSTER);
    define_monster(CT_UNDEAD, "Undead");
    define_monster(CT_STATUE_GARGOYLE, "Guard");
    Item grave = spot(IDR_GRAVE);
    Item prisoner = spot(IDR_PRISONER, ARENA_X + 3, ARENA_Y + 1);
    Item skull = spot(IDR_SKULL, ARENA_X + 3, ARENA_Y + 2);

    wall_in(ARENA_X + 3, ARENA_Y + 1);
    wall_in(c->x, c->y, false);

    PrisonerData(prisoner).set_template_nr(MONSTER);
    SkullData(skull).set_template_nr(MONSTER);
    SkullData(skull).set_max(9);
    CHECK(use(c, grave) == 1);
    CHECK(GraveData(grave).spawned() == 0u);
    CHECK(use(c, prisoner) == 0);
    CHECK(use(c, skull) == 0);
    Item statue = carry_item(c, Carried::pack, 2, {.name = "statuette", .driver = IDR_GARGOYLE});

    CHECK(use(c, statue) == 0);
    CHECK(statue->used == USE_ACTIVE);
    CHECK(made_from(CT_UNDEAD) == 0);
    CHECK(made_from(MONSTER) == 0);
    CHECK(made_from(CT_STATUE_GARGOYLE) == 0);
}

TEST_CASE("crystals: a creature that cannot be placed is thrown away and nothing is made")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    Item cr = crystal(9, 3);

    wall_in(cr->x, cr->y);
    CHECK(use(c, cr) == 1); /* nothing could be made: no more rounds, and the use counts as done */
    CHECK(made_from(MONSTER) == 0);
}

TEST_CASE("crystals: a creature that meditates is made with its mana full")
{
    BlankWorld w;
    Character c = make_player({});

    define_dungeon_monster();
    CharTemplate(MONSTER)->skill[SK_MEDIT][ST_MAX] = 100;
    Item cr = crystal(9, 1);

    CHECK(use(c, cr) == 1);
    Character m = newest(9, c.nr());

    REQUIRE(m);
    CHECK(m->skill[SK_MEDIT][ST_BARE] > 0);
    CHECK(m->a_mana == 1000000);
}
