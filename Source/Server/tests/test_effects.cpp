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
 * The effects (game/effects/effects.cpp, effect_kind.cpp): what each kind
 * does tick by tick to its tile, its character or its item: injuries, the
 * sparkles of magic and the spells' pictures, mists, graves, respawning
 * characters and items; the chain they are run in, and their list.
 */
#include "testutil.h"

#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "core/numbers.h"
#include "game/effects/effect_kind.h"
#include "game/items/item_data.h"
#include "app/game.h"
#include "game/world/effect_ticker.h"
#include "Common/spell_visuals.h"

#include "fixture.h"
#include "command_speaker.h"

namespace {

constexpr int MONSTER = 900, THING = 901; /* templates of the tests' own */
constexpr int X = ARENA_X, Y = ARENA_Y;

int position(int type)
{
    for (int i = 0; i < effect_chain_len; i++) {
        if (effect_chain[i].type == type) {
            return i;
        }
    }
    return -1;
}

/* n ticks of the effects alone */
void run(int n = 1)
{
    for (int i = 0; i < n; i++) {
        game().effect_ticker.tick();
    }
}

/* the number a tile holds in these bits */
int stage(unsigned long long bits, int x = X, int y = Y)
{
    return (int)((Tile::at(x, y)->flags & bits) / (bits & -bits));
}

/* the only effect of the type */
Effect the_effect(int type)
{
    REQUIRE(effects_of(type) == 1);
    for (int n = 1; n < MAXEFFECT; n++) {
        if (Effect(n)->used != USE_EMPTY && Effect(n)->type == type) {
            return Effect(n);
        }
    }
    return Effect();
}

/* the monster's template, that comes back at a place */
void define_monster(int temp, int x, int y, unsigned long long flags = CF_RESPAWN)
{
    define_char_template(temp, {.name = "Monster", .flags = flags});
    world.char_templates[temp].x = (short)x;
    world.char_templates[temp].y = (short)y;
}

int items()
{
    int n = 0;

    for (int in = 1; in < MAXITEM; in++) {
        n += Item(in)->used != USE_EMPTY;
    }
    return n;
}

/* the tiles within two of one, in the order a grave tries them */
const struct {
    int dx, dy;
} near_tiles[] = {{0, 0},  {1, 0},  {-1, 0},  {0, 1},  {0, -1}, {1, 1},  {1, -1}, {-1, 1},  {-1, -1},
                  {2, 0},  {-2, 0}, {0, 2},   {0, -2}, {2, 1},  {2, -1}, {-2, 1}, {-2, -1}, {1, 2},
                  {1, -2}, {-1, 2}, {-1, -2}, {2, 2},  {2, -2}, {-2, 2}, {-2, -2}};

} // namespace

/* ---- the chain ---- */

TEST_CASE("effects: every type once, with a kind")
{
    std::set<int> seen;

    CHECK(effect_chain_len == 10);
    for (int i = 0; i < effect_chain_len; i++) {
        CHECK(effect_chain[i].kind != nullptr);
        CHECK(seen.insert(effect_chain[i].type).second);
    }
}

TEST_CASE("effects: a respawn timer comes before the mist it turns into, so the mist runs in the same tick")
{
    /* the order the original chain of ifs had (see effect_kind.h) */
    CHECK(position(FX_RESPAWNTIMER) >= 0);
    CHECK(position(FX_RESPAWNTIMER) < position(FX_RESPAWNMIST));
    CHECK(position(FX_INJURED) == 0);
    CHECK(position(FX_SPELLVISUAL) == effect_chain_len - 1);
}

TEST_CASE("effects: a tick counts all that are in use, and runs only the active ones")
{
    BlankWorld w;
    Effect a(fx_add_effect(FX_INJURED, 9, X, Y, 0)), b(fx_add_effect(FX_INJURED, 9, X, Y, 0));

    b->used = USE_NONACTIVE;
    globals()->effect_cnt = 77;
    run();
    CHECK(globals()->effect_cnt == 2);
    CHECK(a->duration == 8);
    CHECK(b->duration == 9);
    a->used = b->used = USE_EMPTY;
    run();
    CHECK(globals()->effect_cnt == 0);
}

TEST_CASE("effects: a new one takes the first free number; with none free there is none")
{
    BlankWorld w;

    CHECK(fx_add_effect(FX_INJURED, 1, 2, 3, 4).nr() == 1);
    CHECK(fx_add_effect(FX_INJURED, 1, 2, 3, 4).nr() == 2);
    CHECK(Effect(2)->data[0] == 2u);
    CHECK(Effect(2)->data[1] == 3u);
    CHECK(Effect(2)->data[2] == 4u);
    Effect(1)->used = USE_EMPTY;
    CHECK(fx_add_effect(FX_INJURED, 1, 2, 3, 4).nr() == 1);
    for (int n = 1; n < MAXEFFECT; n++) {
        Effect(n)->used = USE_ACTIVE;
    }
    CHECK(fx_add_effect(FX_INJURED, 1, 2, 3, 4).nr() == 0);
}

TEST_CASE("effects: #effect lists every effect in use by its type's name")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD});
    /* every type, one unknown on each side and one of the free numbers, and an empty slot between */
    const int types[] = {1, 2, 3, 4, 8, 9, 10, 11, 12, 13, 0, 5, 14};
    int n = 1;

    for (int type : types) {
        if (n == 5) {
            n++; /* left empty */
        }
        Effect(n)->used = type == 3 ? USE_NONACTIVE : USE_ACTIVE;
        Effect(n)->type = (unsigned char)type;
        Effect(n)->data[FXD_X] = 100 + n;
        Effect(n)->data[FXD_Y] = 200 + n;
        Effect(n)->data[FXD_TEMPLATE] = 300 + n;
        n++;
    }

    god.c.effectlist();
    CHECK(all_told(god.ear) == "  1: REMINJ \n"
                               "  2: RSPAWN (102,202 t=302)\n"
                               "  3: DTMIST \n"
                               "  4: TSTONE \n"
                               "  6: RSMIST \n"
                               "  7: MCREAT \n"
                               "  8: RSOBJT \n"
                               "  9: RQUEUE \n"
                               " 10: TRMIST \n"
                               " 11: SPELLV \n"
                               " 12: ?????? \n"
                               " 13: ?????? \n"
                               " 14: ?????? \n");
}

/* ---- pictures on a tile ---- */

TEST_CASE("effects: the teleport's mist goes through its stages on the tile and leaves its other marks alone")
{
    BlankWorld w;
    const unsigned long long others = MF_GFX_INJURED | MF_GFX_TOMB | MF_GFX_SPELL | MF_BANK;

    Tile::at(X, Y)->flags = others;
    fx_add_effect(FX_TELEPORTMIST, 0, X, Y, 0);
    for (int n = 1; n <= 18; n++) {
        run();
        CHECK(stage(MF_GFX_DEATH) == n);
        CHECK(effects_of(FX_TELEPORTMIST) == 1);
    }
    run();
    CHECK(Tile::at(X, Y)->flags == others);
    CHECK(effects_of(FX_TELEPORTMIST) == 0);
}

TEST_CASE("effects: one of a type there is no more ends at once")
{
    BlankWorld w;

    fx_add_effect(5, 0, X, Y, 0);
    CHECK(effects_of(5) == 1);
    run();
    CHECK(effects_of(5) == 0);
}

TEST_CASE("effects: an injury's marks go when its time is over")
{
    BlankWorld w;
    const unsigned long long marks = MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2;

    Tile::at(X, Y)->flags = marks | MF_BANK;
    fx_add_effect(FX_INJURED, 3, X, Y, 0);
    run(2);
    CHECK(Tile::at(X, Y)->flags == (marks | MF_BANK));
    run();
    CHECK(Tile::at(X, Y)->flags == MF_BANK);
    CHECK(effects_of(FX_INJURED) == 0);
}

TEST_CASE("effects: a spell visual puts its kind on the tile for 8 ticks; no picture is no effect to see")
{
    BlankWorld w;
    Character c = make_player({});

    c.show_spell_visual(SPELL_VISUAL_NONE);
    run();
    CHECK(stage(MF_GFX_SPELL) == 0);

    for (int n = 1; n < MAXEFFECT; n++) {
        Effect(n)->used = USE_EMPTY;
    }
    c.show_spell_visual(SPELL_VISUAL_PROTECT);
    for (int tick = 1; tick < 8; tick++) {
        run();
        CHECK(stage(MF_GFX_SPELL) == SPELL_VISUAL_PROTECT);
    }
    run();
    CHECK(stage(MF_GFX_SPELL) == 0);
    CHECK(effects_of(FX_SPELLVISUAL) == 0);
}

/* ---- a character comes back ---- */

TEST_CASE("respawning: the timer runs out, a mist rises, and in the middle of it the character stands there")
{
    BlankWorld w;

    define_monster(MONSTER, X, Y);
    Effect fx(fx_add_effect(FX_RESPAWNTIMER, 3, X, Y, MONSTER));
    run(2);
    CHECK(fx->type == FX_RESPAWNTIMER);
    CHECK_FALSE(Tile::at(X, Y).has(MF_MOVEBLOCK));
    run(); /* the mist's first tick is the timer's last */
    CHECK(fx->type == FX_RESPAWNMIST);
    CHECK(Tile::at(X, Y).has(MF_MOVEBLOCK)); /* nobody steps in */
    CHECK(stage(MF_GFX_DEATH) == 1);
    run(7);
    CHECK(stage(MF_GFX_DEATH) == 8);
    CHECK(Tile::at(X, Y)->ch == 0);
    run();
    CHECK(stage(MF_GFX_DEATH) == 9);
    CHECK_FALSE(Tile::at(X, Y).has(MF_MOVEBLOCK));
    Character c(Tile::at(X, Y)->ch);
    REQUIRE(c);
    CHECK(c->temp == MONSTER);
    run(9);
    CHECK(stage(MF_GFX_DEATH) == 18);
    run();
    CHECK(stage(MF_GFX_DEATH) == 0);
    CHECK(effects_of(FX_RESPAWNMIST) == 0);
}

TEST_CASE("respawning: the timer waits while somebody is in the way")
{
    BlankWorld w;
    Character other = make_player({});

    define_monster(MONSTER, X, Y);
    Effect fx(fx_add_effect(FX_RESPAWNTIMER, 1, X, Y, MONSTER));
    run(5);
    CHECK(fx->type == FX_RESPAWNTIMER);
    CHECK(fx->duration == 0);
    game().map.remove(other);
    run();
    CHECK(fx->type == FX_RESPAWNMIST);
}

TEST_CASE("respawning: when it fails it is tried again in five minutes, if the character comes back at all")
{
    for (bool comes_back : {true, false}) {
        INFO("comes back ", comes_back);
        BlankWorld w;

        define_monster(MONSTER, X, Y, comes_back ? CF_RESPAWN : 0);
        world.char_templates[MONSTER].item[0] = THING; /* a thing that cannot be made */
        Effect fx(fx_add_effect(FX_RESPAWNMIST, 8, X, Y, MONSTER));
        run();
        CHECK(Tile::at(X, Y)->ch == 0);
        CHECK(fx->type == (comes_back ? FX_RESPAWNTIMER : FX_RESPAWNMIST));
        CHECK(fx->duration == (comes_back ? minutes(5) : 9));
        CHECK(stage(MF_GFX_DEATH) == (comes_back ? 0 : 9));
    }
}

/* ---- a character dies ---- */

namespace {

/* an NPC that died where it stands: its body in the mist */
struct Dead {
    BlankWorld w;
    Character c;
    int mist = 0;

    Dead()
    {
        define_monster(MONSTER, X + 20, Y + 30);
        c = make_npc({.name = "Rat"});
        c->temp = MONSTER;
        c->flags |= CF_BODY | CF_RESPAWN;
        mist = fx_add_effect(FX_DEATHMIST, 0, X, Y, c.nr()).nr();
    }
};

} // namespace

TEST_CASE("the death mist: the body lies in it for nine ticks, and it is gone after nineteen")
{
    Dead d;

    for (int n = 1; n <= 18; n++) {
        INFO("tick ", n);
        run();
        CHECK(stage(MF_GFX_DEATH) == n);
        CHECK((Tile::at(X, Y)->ch == (unsigned)d.c.nr()) == (n < 9));
    }
    run();
    CHECK(stage(MF_GFX_DEATH) == 0);
    CHECK(effects_of(FX_DEATHMIST) == 0);
}

TEST_CASE("the death mist: who had nothing on him is gone, and comes back in four to five minutes, or after its "
          "template's time and up to a quarter more; or never")
{
    const struct {
        const char *name;
        int temp, wait, more;
        bool comes_back;
        int own_minutes = 0;
    } rows[] = {{"a monster", MONSTER, minutes(4), minutes(1), true},
                {"one whose template says twenty minutes", MONSTER, minutes(20), minutes(5), true, 20},
                {"one that does not come back", MONSTER, 0, 1, false},
                {"one of no template", 0, 0, 1, false}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        Dead d;

        if (r.temp) {
            define_monster(r.temp, X + 20, Y + 30);
            game().world.char_templates[r.temp].npc.respawn_minutes = r.own_minutes;
        }
        d.c->temp = (unsigned short)r.temp;
        d.c->flags &= ~(unsigned long long)CF_RESPAWN;
        d.c->flags |= r.comes_back || !r.temp ? CF_RESPAWN : 0;
        run(8);
        CHECK(d.c->used == USE_ACTIVE);
        srandom(9);
        const int roll = RANDOM(r.more);
        srandom(9);
        run();
        CHECK(d.c->used == USE_EMPTY);
        CHECK(effects_of(FX_TOMB) == 0);
        CHECK(effects_of(FX_RESPAWNTIMER) == r.comes_back);
        if (r.comes_back) {
            Effect timer = the_effect(FX_RESPAWNTIMER);
            CHECK(timer->duration == r.wait + roll - 1); /* its first tick was this one */
            CHECK(timer->data[FXD_X] == (unsigned)(X + 20));
            CHECK(timer->data[FXD_Y] == (unsigned)(Y + 30));
            CHECK(timer->data[FXD_TEMPLATE] == (unsigned)r.temp);
        }
    }
}

TEST_CASE("the death mist: anything he had, in the pack, worn, in the hand or gold, goes into a grave")
{
    for (int what = 0; what < 6; what++) {
        INFO("what ", what);
        Dead d;

        Effect(d.mist)->data[FXD_KILLER] = 4711;
        if (what == 0) {
            carry_item(d.c, Carried::pack, 0);
        } else if (what == 1) {
            carry_item(d.c, Carried::pack, MAXINV - 1);
        } else if (what == 2) {
            carry_item(d.c, Carried::worn, 0);
        } else if (what == 3) {
            carry_item(d.c, Carried::worn, MAXWORN - 1);
        } else if (what == 4) {
            carry_item(d.c, Carried::hand);
        } else {
            d.c->gold = 1;
        }
        run(9);
        CHECK(d.c->used == USE_ACTIVE); /* he lies in it */
        CHECK(effects_of(FX_RESPAWNTIMER) == 0);
        Effect tomb = the_effect(FX_TOMB);
        CHECK(tomb->duration == 1);
        CHECK(tomb->data[FXD_X] == (unsigned)X);
        CHECK(tomb->data[FXD_Y] == (unsigned)Y);
        CHECK(tomb->data[FXD_CHAR] == (unsigned)d.c.nr());
        CHECK(tomb->data[FXD_KILLER] == 4711u);
        CHECK(Tile::at(X, Y).has(MF_MOVEBLOCK));
    }
}

TEST_CASE("the grave: on the first free tile of the twenty-five around, the nearest first")
{
    for (size_t n = 0; n < std::size(near_tiles); n++) {
        INFO("free from place ", n);
        Dead d;

        d.c->gold = 1;
        for (size_t k = 0; k < n; k++) {
            Tile::at(X + near_tiles[k].dx, Y + near_tiles[k].dy)->flags |= MF_MOVEBLOCK;
        }
        run(9);
        Effect tomb = the_effect(FX_TOMB);
        CHECK(tomb->data[FXD_X] == (unsigned)(X + near_tiles[n].dx));
        CHECK(tomb->data[FXD_Y] == (unsigned)(Y + near_tiles[n].dy));
    }
}

TEST_CASE("the grave: not where somebody is or comes to, where an item lies, on a wall, a death trap or a painted tile")
{
    for (int what = 0; what < 6; what++) {
        INFO("what ", what);
        Dead d;
        Tile t = Tile::at(X, Y);

        d.c->gold = 1;
        run(8);
        if (what == 0) {
            t = Tile::at(X + 1, Y); /* (the body itself stood on the first) */
            Tile::at(X, Y)->flags |= MF_MOVEBLOCK;
            t->ch = 4711;
        } else if (what == 1) {
            t->to_ch = 4711;
            d.c->tox = X + 5; /* somebody else's step: he does not take it away with him */
        } else if (what == 2) {
            t->it = 4711;
        } else if (what == 3) {
            t->flags |= MF_MOVEBLOCK;
        } else if (what == 4) {
            t->flags |= MF_DEATHTRAP;
        } else {
            t->fsprite = 1;
        }
        run();
        CHECK(the_effect(FX_TOMB)->data[FXD_X] == (unsigned)(what == 0 ? X - 1 : X + 1));
    }
}

TEST_CASE("the grave: with no room for it all he had is lost, and he comes back in five to fifteen minutes, or never")
{
    for (bool comes_back : {true, false}) {
        INFO("comes back ", comes_back);
        Dead d;
        Item it = carry_item(d.c, Carried::pack, 0);

        if (!comes_back) {
            d.c->flags &= ~(unsigned long long)CF_RESPAWN;
        }
        for (const auto &t : near_tiles) {
            Tile::at(X + t.dx, Y + t.dy)->flags |= MF_MOVEBLOCK;
        }
        run(8);
        srandom(9);
        const int roll = RANDOM(minutes(10));
        srandom(9);
        CHECK(has(logged([] { run(); }), "could not drop grave"));
        CHECK(it->used == USE_EMPTY);
        CHECK(d.c->used == USE_EMPTY);
        CHECK(effects_of(FX_TOMB) == 0);
        CHECK(effects_of(FX_RESPAWNTIMER) == comes_back);
        if (comes_back) {
            Effect timer = the_effect(FX_RESPAWNTIMER);
            CHECK(timer->duration == minutes(5) + roll - 1);
            CHECK(timer->data[FXD_X] == (unsigned)(X + 20));
            CHECK(timer->data[FXD_Y] == (unsigned)(Y + 30));
            CHECK(timer->data[FXD_TEMPLATE] == (unsigned)MONSTER);
        }
    }
}

namespace {

/* a player that died where there is no room for a grave: a wall on each of the near tiles but the first `open` around */
struct DeadPlayer : Dead {
    Item sword;

    explicit DeadPlayer(size_t open)
    {
        sword = carry_item(c, Carried::pack, 0);
        c->flags &= ~(unsigned long long)CF_RESPAWN;
        c->corpse.was_player = 1;
        define_item_template(IT_TOMBSTONE, {.name = "Tombstone", .driver = IDR_TOMB});
        for (size_t n = 0; n < std::size(near_tiles); n++) {
            if (n == 0 || n > open) {
                Tile::at(X + near_tiles[n].dx, Y + near_tiles[n].dy)->flags |= MF_MOVEBLOCK;
            }
        }
    }
    bool has_a_grave()
    {
        CHECK(sword->used == USE_ACTIVE);
        CHECK(sword->carried == c.nr());
        return effects_of(FX_TOMB) == 1;
    }
};

/* the grave of a monster, or of a player, on the n-th of the near tiles, with so many things in it */
struct OldGrave {
    Item stone;
    Character body;

    OldGrave(size_t n, int things, int left = 100, bool of_player = false)
    {
        const int x = X + near_tiles[n].dx, y = Y + near_tiles[n].dy;

        stone = make_item({.name = "grave", .flags = 0, .driver = IDR_TOMB, .x = x, .y = y});
        stone->max_age[0] = 1000;
        stone->current_age[0] = (unsigned)(1000 - left);
        body = make_npc({.name = "Rat", .x = X + 20 + (int)n, .y = Y + 20});
        game().map.remove(body);
        body->x = (short)x;
        body->y = (short)y;
        body->temp = MONSTER;
        body->flags |= CF_BODY | CF_RESPAWN;
        body->corpse.was_player = of_player;
        TombData(stone).set_body(body.nr());
        for (int k = 0; k < things; k++) {
            carry_item(body, k % 2 ? Carried::worn : Carried::pack, k);
        }
    }
    bool stands() const
    {
        return stone->used == USE_ACTIVE && Tile::at(stone->x, stone->y).item() == stone && body->used == USE_ACTIVE;
    }
    int things() const
    {
        int n = 0;

        for ([[maybe_unused]] auto [slot, it] : body.inventory()) {
            n++;
        }
        for ([[maybe_unused]] auto [slot, it] : body.worn()) {
            n++;
        }
        return n;
    }
};

} // namespace

TEST_CASE("the grave: with no room for a player's, the mist plays on and on until there is, and nothing is lost")
{
    DeadPlayer d(0);

    for (int n = 1; n <= 50; n++) {
        INFO("tick ", n);
        run();
        CHECK(stage(MF_GFX_DEATH) == (n - 1) % 18 + 1);
    }
    CHECK_FALSE(d.has_a_grave());
    CHECK(Tile::at(X, Y)->ch == (unsigned)d.c.nr());

    Tile::at(X - 2, Y)->flags &= ~MF_MOVEBLOCK;
    run(); /* the 51st: at once, not only in the middle of the mist */
    CHECK(d.has_a_grave());
    CHECK(the_effect(FX_TOMB)->data[FXD_X] == (unsigned)(X - 2));
    CHECK(Tile::at(X, Y)->ch == 0);
    CHECK(stage(MF_GFX_DEATH) == 15);
    run(4); /* and then it ends */
    CHECK(effects_of(FX_DEATHMIST) == 0);
    CHECK(stage(MF_GFX_DEATH) == 0);
}

TEST_CASE("the grave: one, wherever in its steps the mist is when there is room at last")
{
    for (int step = 1; step <= 18; step++) {
        INFO("step ", step);
        DeadPlayer d(0);

        run(18 + step - 1);
        Tile::at(X - 2, Y)->flags &= ~MF_MOVEBLOCK;
        Tile::at(X + 2, Y)->flags &= ~MF_MOVEBLOCK;
        run();
        CHECK(stage(MF_GFX_DEATH) == step);
        CHECK(d.has_a_grave());
        run(18 - step + 1); /* the mist ends */
        CHECK(effects_of(FX_DEATHMIST) == 0);
        CHECK(d.has_a_grave());
    }
}

TEST_CASE(
        "making room for a player's grave: an empty one of a monster goes at once, and the monster comes back when it "
        "would have")
{
    DeadPlayer d(3);
    const OldGrave players(1, 0, 100, true), full(2, 6), empty(3, 0, 700);
    const Tile where = Tile::at(empty.stone->x, empty.stone->y);
    const int dark = where->light;

    empty.stone->light[0] = 40;
    game().map.add_light(where.x(), where.y(), 40);
    run(8);
    CHECK(empty.stands());
    srandom(9);
    const int roll = RANDOM(minutes(1));
    srandom(9);
    run();
    CHECK(d.has_a_grave());
    CHECK(the_effect(FX_TOMB)->data[FXD_X] == (unsigned)(X + near_tiles[3].dx));
    CHECK(the_effect(FX_TOMB)->data[FXD_Y] == (unsigned)(Y + near_tiles[3].dy));
    CHECK(empty.stone->used == USE_EMPTY);
    CHECK(empty.body->used == USE_EMPTY);
    CHECK(where->light == dark);
    CHECK(the_effect(FX_RESPAWNTIMER)->duration == 700 + minutes(1) + roll - 1); /* its first tick was this one */
    CHECK(players.stands());
    CHECK(full.stands());
}

TEST_CASE("making room for a player's grave: of the nearly empty ones the first to go is put into the last, with its "
          "money")
{
    DeadPlayer d(4);
    const OldGrave full(1, 6, 10), last(2, 5, 900), first(3, 4, 200), other(4, 1, 300);
    const Item held = carry_item(first.body, Carried::hand);

    first.body->gold = 70;
    last.body->gold = 5;
    run(9);
    CHECK(d.has_a_grave());
    CHECK(the_effect(FX_TOMB)->data[FXD_X] == (unsigned)(X + near_tiles[3].dx));
    CHECK(the_effect(FX_TOMB)->data[FXD_Y] == (unsigned)(Y + near_tiles[3].dy));
    CHECK(first.stone->used == USE_EMPTY);
    CHECK(last.stands());
    CHECK(last.things() == 10);
    CHECK(held->used == USE_ACTIVE);
    CHECK(last.body->gold == 75);
    for (auto [slot, it] : last.body.inventory()) {
        CHECK(it->used == USE_ACTIVE);
        CHECK(it->carried == last.body.nr());
    }
    CHECK(full.stands());
    CHECK(other.stands());
}

TEST_CASE("making room for a player's grave: what stays as it is")
{
    enum Case {
        one_alone,
        both_with_much,
        of_players,
        for_a_monster,
        somebody_on_it
    };

    for (const Case what : {one_alone, both_with_much, of_players, for_a_monster, somebody_on_it}) {
        INFO("case ", (int)what);
        DeadPlayer d(2);
        const int things = what == both_with_much ? 6 : what == one_alone || what == somebody_on_it ? 2 : 0;
        const OldGrave a(1, things, 100, what == of_players),
                b(2, what == one_alone ? 6 : things, 100, what == of_players);

        if (what == for_a_monster) {
            d.c->corpse.was_player = 0;
        } else if (what == somebody_on_it) { /* no use to take one away */
            Tile::at(X + near_tiles[1].dx, Y + near_tiles[1].dy)->to_ch = 4711;
            Tile::at(X + near_tiles[2].dx, Y + near_tiles[2].dy)->ch = 4711;
        }
        run(30);
        CHECK(a.stands());
        CHECK(b.stands());
        CHECK(effects_of(FX_TOMB) == 0);
        CHECK((d.sword->used == USE_ACTIVE) == (what != for_a_monster));
    }
}

TEST_CASE("making room for a player's grave: what a monster left for somebody's quest stays in its own grave")
{
    DeadPlayer d(2);
    const OldGrave quest(1, 1, 100), other(2, 1, 900);

    Item(quest.body->item[0])->driver = IDR_QUESTITEM; /* in the one that would go */
    run(9);
    CHECK(d.has_a_grave());
    CHECK(quest.stands());
    CHECK(quest.things() == 2);
    CHECK(other.stone->used == USE_EMPTY);
}

TEST_CASE("the tomb: it rises through its stages, then the stone stands there with the body and says who, by whom and "
          "when")
{
    const struct {
        int day;
        const char *text;
    } days[] = {{1, "1st"}, {2, "2nd"}, {3, "3rd"}, {4, "4th"}, {21, "21st"}};

    for (const auto &r : days) {
        for (bool killed : {false, true}) {
            INFO("day ", r.day, " killed ", killed);
            BlankWorld w;
            Character dead = make_npc({.name = "Rat", .x = X + 9, .y = Y + 9});
            Character killer = make_npc({.name = "Cat", .x = X + 12, .y = Y});

            define_item_template(IT_TOMBSTONE, {.name = "Tombstone", .driver = IDR_TOMB});
            world.item_templates[IT_TOMBSTONE].max_age[0] = 100;
            dead->corpse.was_player = killed;
            globals()->mdday = r.day;
            globals()->mdyear = 12;
            Tile::at(X, Y)->flags = MF_MOVEBLOCK | MF_BANK;
            Effect fx(fx_add_effect(FX_TOMB, 0, X, Y, dead.nr()));
            fx->data[FXD_KILLER] = killed ? (unsigned)killer.nr() : 0;
            for (int n = 1; n <= 28; n++) {
                run();
                CHECK(stage(MF_GFX_TOMB) == n);
            }
            CHECK(Tile::at(X, Y)->it == 0);
            CHECK(has(logged([] { run(); }), "grave done"));
            CHECK(effects_of(FX_TOMB) == 0);
            CHECK(Tile::at(X, Y)->flags == MF_BANK);
            Item stone(Tile::at(X, Y)->it);
            REQUIRE(stone);
            CHECK(stone->temp == IT_TOMBSTONE);
            CHECK(TombData(stone).body() == (unsigned)dead.nr());
            CHECK(stone->max_age[0] == (killed ? 400u : 100u)); /* a player's stays longer */
            CHECK(std::string(stone->description) == std::string("Here rests Rat, killed by ") +
                                                             (killed ? "Cat" : "unknown causes") + " on the " + r.text +
                                                             " day of the Year 12.");
            CHECK(dead->x == X);
            CHECK(dead->y == Y);
        }
    }
}

TEST_CASE("the tomb: with no item free for a stone it waits until there is one")
{
    BlankWorld w;
    Character dead = make_npc({.name = "Rat", .x = X + 9, .y = Y + 9});

    define_item_template(IT_TOMBSTONE, {.name = "Tombstone", .driver = IDR_TOMB});
    for (int in = 1; in < MAXITEM; in++) {
        Item(in)->used = USE_NONACTIVE;
    }
    fx_add_effect(FX_TOMB, 0, X, Y, dead.nr());
    for (int n = 1; n <= 35; n++) {
        run();
    }
    CHECK(effects_of(FX_TOMB) == 1);
    CHECK(Tile::at(X, Y)->it == 0);
    Item(5)->used = USE_EMPTY;
    run();
    CHECK(effects_of(FX_TOMB) == 0);
    CHECK(Tile::at(X, Y)->it == 5);
    CHECK(TombData(Item(5)).body() == (unsigned)dead.nr());
}

/* ---- items ---- */

TEST_CASE("an item's animation: a frame every second tick, then the item is gone, and a monster may come of it")
{
    for (bool monster : {false, true}) {
        INFO("monster ", monster);
        BlankWorld w;
        Item it = make_item({.x = X, .y = Y});

        define_monster(MONSTER, 0, 0);
        it->status[1] = 10;
        fx_add_effect(FX_ITEMANIM, 6, it.nr(), monster ? MONSTER : 0, 0);
        const int frames[] = {10, 11, 11, 12, 12};
        for (int frame : frames) {
            run();
            CHECK(it->status[1] == frame);
            CHECK(Tile::at(X, Y)->it == (unsigned)it.nr());
        }
        run();
        CHECK(it->used == USE_EMPTY);
        CHECK(Tile::at(X, Y)->it == 0);
        CHECK(effects_of(FX_ITEMANIM) == 0);
        Character c(Tile::at(X, Y)->ch);
        CHECK((c.nr() != 0) == monster);
        if (monster) {
            CHECK(c->temp == MONSTER);
            CHECK(c->dir == DX_RIGHTUP);
            CHECK(c->status == 6);
        }
    }
}

TEST_CASE("an item comes back: when its time is over, in place of what lies there")
{
    for (bool old_there : {false, true}) {
        INFO("something lies there ", old_there);
        BlankWorld w;
        Item old;

        if (old_there) {
            old = make_item({.name = "old", .x = X, .y = Y});
        }
        define_item_template(THING, {.name = "wall", .flags = IF_MOVEBLOCK});
        for (int x = X - 3; x <= X + 3; x++) { /* a corridor */
            Tile::at(x, Y - 1)->flags = Tile::at(x, Y + 1)->flags = MF_MOVEBLOCK;
        }
        REQUIRE(game().visibility.can_go(X - 1, Y, X + 1, Y) != 0);
        fx_add_effect(FX_RESPAWNITEM, 2, X, Y, THING);
        run(2);
        CHECK(Tile::at(X, Y)->it == (unsigned)old.nr());
        run();
        Item it(Tile::at(X, Y)->it);
        REQUIRE(it);
        CHECK(it->temp == THING);
        CHECK(it->x == X);
        CHECK(it->y == Y);
        CHECK(items() == 1);
        CHECK(effects_of(FX_RESPAWNITEM) == 0);
        CHECK(game().visibility.can_go(X - 1, Y, X + 1, Y) == 0); /* it blocks the way at once */
    }
}

TEST_CASE("an item comes back: with somebody in the way it is tried again after a minute, and what lay there stays")
{
    BlankWorld w;
    Item old = make_item({.name = "old", .x = X, .y = Y});
    Character c = make_player({});

    define_item_template(THING, {.name = "wall"});
    Effect fx(fx_add_effect(FX_RESPAWNITEM, 0, X, Y, THING));
    run();
    CHECK(fx->duration == minutes(1));
    CHECK(Tile::at(X, Y)->it == (unsigned)old.nr());
    CHECK(old->used == USE_ACTIVE);
    CHECK(items() == 1);
    game().map.remove(c);
    fx->duration = 0;
    run();
    CHECK(Item(Tile::at(X, Y)->it)->temp == THING);
}

TEST_CASE("an item comes back: when it cannot be made what lay there stays, and it is tried again after a minute")
{
    BlankWorld w;
    const Item old = make_item({.name = "old", .x = X, .y = Y});
    const Effect fx(fx_add_effect(FX_RESPAWNITEM, 0, X, Y, 900)); /* there is no template 900 */

    run();
    CHECK(old->used == USE_ACTIVE);
    CHECK(Tile::at(X, Y)->it == (unsigned)old.nr());
    CHECK(fx->used == USE_ACTIVE);
    CHECK(fx->duration == minutes(1));
}

TEST_CASE("an item comes back: not while a support beam is up within two tiles; it is tried again in fifteen minutes")
{
    BlankWorld w;

    for (int dy = -3; dy <= 3; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            INFO("beam at ", dx, ",", dy);
            Item beam = make_item({.name = "beam", .x = X + dx, .y = Y + dy});
            const bool near = abs(dx) <= 2 && abs(dy) <= 2;

            define_item_template(THING, {.name = "wall"});
            beam->temp = IT_SUPPORTBEAM;
            beam->active = 1;
            Effect fx(fx_add_effect(FX_RESPAWNITEM, 0, X, Y, THING));
            run();
            CHECK((fx->duration == minutes(15)) == near);
            CHECK(effects_of(FX_RESPAWNITEM) == near);
            if (!dx && !dy) {
                CHECK(Tile::at(X, Y)->it == (unsigned)beam.nr());
            }
            fx->used = USE_EMPTY; /* clean ground for the next */
            for (Tile t : {Tile::at(X, Y), Tile::at(X + dx, Y + dy)}) {
                if (Item there = t.item()) {
                    there->used = USE_EMPTY;
                    t->it = 0;
                }
            }
        }
    }

    for (bool is_beam : {true, false}) { /* one that is not up, and something else that is */
        const int x = X + (is_beam ? 0 : 20);
        Item it = make_item({.x = x + 1, .y = Y});

        define_item_template(THING, {.name = "wall"});
        it->temp = is_beam ? IT_SUPPORTBEAM : THING;
        it->active = !is_beam;
        fx_add_effect(FX_RESPAWNITEM, 0, x, Y, THING);
        run();
        CHECK(effects_of(FX_RESPAWNITEM) == 0);
    }
}

TEST_CASE("queued spells: the effect takes its marks from the character when its time is over, and no others")
{
    BlankWorld w;
    Character c = make_player({});

    for (int duration : {2, 1}) {
        INFO("duration ", duration);
        c->any.queued_spells = 0x0f;
        fx_add_effect(FX_UNQUEUESPELL, duration, c.nr(), 0x35, 0);
        if (duration == 2) {
            run();
            CHECK(c->any.queued_spells == 0x0f);
        }
        run();
        CHECK(c->any.queued_spells == 0x0a);
        CHECK(effects_of(FX_UNQUEUESPELL) == 0);
    }
}
