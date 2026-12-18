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
 * Characterisation tests for creating and placing: items and characters
 * from templates (unique items, a full item pool or character table, NPCs
 * with their rare weapons, bonus items and belts), dropping items and
 * characters on the map (exactly, near a tile, near a tile seen from
 * another), moving characters, and putting items into, out of and off a
 * character. Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <set>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

void fold_item(Digest &d, int in)
{
    d.add(in);
    if (in > 0 && in < MAXITEM) {
        fold_bytes(d, &world.items[in], sizeof(world.items[in]));
    }
}

/* everything cn carries, wears, holds, casts and keeps, then the record */
void fold_char_and_items(Digest &d, int cn)
{
    d.add(cn);
    if (cn <= 0 || cn >= MAXCHARS) {
        return;
    }
    struct character &c = world.chars[cn];
    for (int n = 0; n < 40; n++) {
        fold_item(d, (int)c.item[n]);
    }
    for (int n = 0; n < 20; n++) {
        fold_item(d, (int)c.worn[n]);
        fold_item(d, (int)c.spell[n]);
    }
    if (!(c.citem & 0x80000000)) {
        fold_item(d, (int)c.citem);
    }
    fold_char(d, cn);
}

/* a character's items and the character go again (the old code's way) */
void scrap(int cn)
{
    if (cn > 0 && cn < MAXCHARS) {
        Character(cn).destroy_items();
        world.chars[cn].used = USE_EMPTY;
    }
}

/* the tiles around (x, y): who and what is there, and the light */
void fold_area(Digest &d, int x, int y, int r)
{
    for (int yy = y - r; yy <= y + r; yy++) {
        for (int xx = x - r; xx <= x + r; xx++) {
            if (xx < 0 || yy < 0 || xx >= MAPX || yy >= MAPY) {
                continue;
            }
            struct map &t = world.map[xx + yy * MAPX];
            d.add(t.ch);
            d.add(t.to_ch);
            d.add(t.it);
            d.add(t.light);
        }
    }
}

} // namespace

TEST_CASE("rules: creating items from templates: unique items, unused templates, a full item pool")
{
    OpenWorld w;
    Digest d;

    game().item_pool.init();
    capture_stderr([&] {
        std::vector<int> made;
        for (int t = -2; t < MAXTITEM + 2; t++) {
            int in = Item::create(t).nr();
            fold_item(d, in);
            if (in && world.item_templates[t].flags & IF_UNIQUE) {
                fold_item(d, Item::create(t).nr()); /* a second one: refused */
            }
            if (in) {
                made.push_back(in);
            }
        }
        d.add((long long)made.size());
        /* give some back: the pool finds them again */
        for (size_t i = 0; i < made.size(); i += 3) {
            world.items[made[i]].used = USE_EMPTY;
        }
        for (int k = 0; k < 2000; k++) {
            fold_item(d, Item::create(1 + k % 200).nr());
        }
        /* a unique item in the very last slot, and no other one */
        for (int t = 1; t < MAXTITEM; t++) {
            if (!world.item_templates[t].used || !(world.item_templates[t].flags & IF_UNIQUE)) {
                continue;
            }
            for (int in = 1; in < MAXITEM; in++) {
                if (world.items[in].used != USE_EMPTY && world.items[in].temp == t) {
                    world.items[in].used = USE_EMPTY;
                }
            }
            world.items[MAXITEM - 1] = world.item_templates[t];
            world.items[MAXITEM - 1].temp = t;
            world.items[MAXITEM - 1].used = USE_ACTIVE;
            fold_item(d, Item::create(t).nr());
            world.items[MAXITEM - 1].used = USE_EMPTY;
            fold_item(d, Item::create(t).nr());
            break;
        }
        game().item_pool.init();
        /* no room at all */
        std::vector<int> was;
        for (int in = 1; in < MAXITEM; in++) {
            if (world.items[in].used == USE_EMPTY) {
                was.push_back(in);
                world.items[in].used = USE_ACTIVE;
            }
        }
        game().item_pool.init();
        fold_item(d, Item::create(1).nr());
        world.items[MAXITEM - 7].used = USE_EMPTY;
        fold_item(d, Item::create(1).nr());
        for (int in : was) {
            world.items[in].used = USE_EMPTY;
        }
        game().item_pool.init();
    });
    CHECK(d.h == 15669476976082163130ULL);
}

TEST_CASE("rules: creating characters from templates, with and without their items, names, a full table")
{
    OpenWorld w;
    Digest d;

    Rng r(0xc4a7);

    game().item_pool.init();
    srandom(71);
    capture_stderr([&] {
        for (int t = 1; t < MAXTCHARS; t += 3) {
            if (!world.char_templates[t].used) {
                continue;
            }
            /* what a template should not pass on: actions, spells, data */
            struct character keep = world.char_templates[t];
            struct character &tc = world.char_templates[t];
            if (r.next(2)) {
                tc.attack_cn = r.range(1, 100);
                tc.goto_x = r.range(1, 100);
                tc.misc_action = r.range(1, 5);
                tc.skill_nr = r.range(1, 40);
                for (int m = 0; m < 20; m++) {
                    tc.spell[m] = r.next(3) == 0 ? r.range(1, 1000) : 0;
                }
                for (int m = 0; m < 100; m++) {
                    tc.data[m] = r.range(0, 1000);
                }
                tc.citem = r.next(2) ? r.range(1, 300) : 0;
            }
            int cn = Character::create(t, (t / 3) % 2).nr();
            fold_char_and_items(d, cn);
            scrap(cn);
            world.char_templates[t] = keep;
        }
        /* items run out halfway: the character goes again */
        int t = 0;
        for (int k = 1; k < MAXTCHARS; k++) {
            int items = 0;
            for (int n = 0; n < 40; n++) {
                items += world.char_templates[k].item[n] != 0;
            }
            if (world.char_templates[k].used && items >= 3) {
                t = k;
                break;
            }
        }
        REQUIRE(t);
        std::vector<int> was;
        for (int in = 1; in < MAXITEM; in++) {
            if (world.items[in].used == USE_EMPTY) {
                was.push_back(in);
                world.items[in].used = USE_ACTIVE;
            }
        }
        for (int k = 0; k < 2; k++) {
            world.items[was[k]].used = USE_EMPTY;
        }
        game().item_pool.init();
        int before = 0;
        for (int cn = 1; cn < MAXCHARS; cn++) {
            before += world.chars[cn].used != USE_EMPTY;
        }
        int cn = Character::create(t, 1).nr();
        d.add(cn);
        int after = 0;
        for (int c = 1; c < MAXCHARS; c++) {
            after += world.chars[c].used != USE_EMPTY;
        }
        d.add(after - before);
        d.add(world.items[was[0]].used);
        d.add(world.items[was[1]].used);
        for (int in : was) {
            world.items[in].used = USE_EMPTY;
        }
        game().item_pool.init();
        /* no free character */
        std::vector<int> free_chars;
        for (int c = 1; c < MAXCHARS; c++) {
            if (world.chars[c].used == USE_EMPTY) {
                free_chars.push_back(c);
                world.chars[c].used = USE_NONACTIVE;
            }
        }
        d.add(Character::create(t, 0).nr());
        d.add(Npc::spawn(t, 0).nr());
        for (int c : free_chars) {
            world.chars[c].used = USE_EMPTY;
        }
    });
    CHECK(d.h == 17698280080900365500ULL);
}

TEST_CASE("rules: NPCs from templates: rare weapons for the evil, bonus items, belts, mana, dropping them")
{
    OpenWorld w;
    Digest d;

    ensure_see_map();
    game().item_pool.init();
    srandom(73);
    capture_stderr([&] {
        Rng r(0x5ba4);
        for (int round = 0; round < 12; round++) {
            for (int t = 1; t < MAXTCHARS; t++) {
                if (!world.char_templates[t].used) {
                    continue;
                }
                /* after three rounds of all, only the evil without meditation: their bonus item chances */
                if (round >= 3 &&
                    (world.char_templates[t].alignment >= 0 || world.char_templates[t].skill[SK_MEDIT][0])) {
                    continue;
                }
                int drop = round == 2 && t % 4 == 0;
                struct character keep = world.char_templates[t];
                if (round == 1) {
                    for (int m = 0; m < 20; m++) {
                        world.char_templates[t].spell[m] = r.next(3) == 0 ? r.range(1, 1000) : 0;
                    }
                }
                int cn = Npc::spawn(t, drop).nr();
                world.char_templates[t] = keep;
                fold_char_and_items(d, cn);
                if (cn && drop) {
                    fold_area(d, world.chars[cn].x, world.chars[cn].y, 1);
                    game().map.remove(Character(cn));
                }
                scrap(cn);
            }
        }
        d.add(world.globals->npcs_created);
        /* the weapons an evil or a good NPC gets */
        std::vector<int> npcs = chars_where(is_npc, 50);
        int evil = 0, good = 0;
        for (int cn : npcs) {
            if (world.chars[cn].alignment < 0 && !evil) {
                evil = cn;
            }
            if (world.chars[cn].alignment >= 0 && !good) {
                good = cn;
            }
        }
        REQUIRE(evil);
        REQUIRE(good);
        const int weapons[] = {IT_BRONZE_DAGGER,
                               IT_STEEL_DAGGER,
                               IT_GOLDEN_DAGGER,
                               IT_CRYSTAL_DAGGER,
                               IT_TITANIUM_DAGGER,
                               IT_BRONZE_SWORD,
                               IT_STEEL_SWORD,
                               IT_GOLDEN_SWORD,
                               IT_CRYSTAL_SWORD,
                               IT_TITANIUM_SWORD,
                               IT_BRONZE_TWOHANDER,
                               IT_STEEL_TWOHANDER,
                               IT_GOLDEN_TWOHANDER,
                               IT_CRYSTAL_TWOHANDER,
                               IT_TITANIUM_TWOHANDER,
                               1,
                               2,
                               3};
        for (int k = 0; k < 30000; k++) {
            int temp = weapons[k % 18];
            int in = Item::create_for(temp, Character(k % 5 ? evil : good)).nr();
            d.add(in ? world.items[in].temp : -1);
            if (in) {
                world.items[in].used = USE_EMPTY;
            }
        }
    });
    CHECK(d.h == 16058355811107162025ULL);
}

TEST_CASE("rules: an evil character's weapon can become the Gorn, Kwai, Purple or Skua version of itself")
{
    const int rows[15][5] = {
            {IT_BRONZE_DAGGER, IT_GORN_BRONZE_DAGGER, IT_KWAI_BRONZE_DAGGER, IT_PURPLE_BRONZE_DAGGER,
             IT_SKUA_BRONZE_DAGGER},
            {IT_STEEL_DAGGER, IT_GORN_STEEL_DAGGER, IT_KWAI_STEEL_DAGGER, IT_PURPLE_STEEL_DAGGER, IT_SKUA_STEEL_DAGGER},
            {IT_GOLDEN_DAGGER, IT_GORN_GOLDEN_DAGGER, IT_KWAI_GOLDEN_DAGGER, IT_PURPLE_GOLDEN_DAGGER,
             IT_SKUA_GOLDEN_DAGGER},
            {IT_CRYSTAL_DAGGER, IT_GORN_CRYSTAL_DAGGER, IT_KWAI_CRYSTAL_DAGGER, IT_PURPLE_CRYSTAL_DAGGER,
             IT_SKUA_CRYSTAL_DAGGER},
            {IT_TITANIUM_DAGGER, IT_GORN_TITANIUM_DAGGER, IT_KWAI_TITANIUM_DAGGER, IT_PURPLE_TITANIUM_DAGGER,
             IT_SKUA_TITANIUM_DAGGER},
            {IT_BRONZE_SWORD, IT_GORN_BRONZE_SWORD, IT_KWAI_BRONZE_SWORD, IT_PURPLE_BRONZE_SWORD, IT_SKUA_BRONZE_SWORD},
            {IT_STEEL_SWORD, IT_GORN_STEEL_SWORD, IT_KWAI_STEEL_SWORD, IT_PURPLE_STEEL_SWORD, IT_SKUA_STEEL_SWORD},
            {IT_GOLDEN_SWORD, IT_GORN_GOLDEN_SWORD, IT_KWAI_GOLDEN_SWORD, IT_PURPLE_GOLDEN_SWORD, IT_SKUA_GOLDEN_SWORD},
            {IT_CRYSTAL_SWORD, IT_GORN_CRYSTAL_SWORD, IT_KWAI_CRYSTAL_SWORD, IT_PURPLE_CRYSTAL_SWORD,
             IT_SKUA_CRYSTAL_SWORD},
            {IT_TITANIUM_SWORD, IT_GORN_TITANIUM_SWORD, IT_KWAI_TITANIUM_SWORD, IT_PURPLE_TITANIUM_SWORD,
             IT_SKUA_TITANIUM_SWORD},
            {IT_BRONZE_TWOHANDER, IT_GORN_BRONZE_TWOHANDER, IT_KWAI_BRONZE_TWOHANDER, IT_PURPLE_BRONZE_TWOHANDER,
             IT_SKUA_BRONZE_TWOHANDER},
            {IT_STEEL_TWOHANDER, IT_GORN_STEEL_TWOHANDER, IT_KWAI_STEEL_TWOHANDER, IT_PURPLE_STEEL_TWOHANDER,
             IT_SKUA_STEEL_TWOHANDER},
            {IT_GOLDEN_TWOHANDER, IT_GORN_GOLDEN_TWOHANDER, IT_KWAI_GOLDEN_TWOHANDER, IT_PURPLE_GOLDEN_TWOHANDER,
             IT_SKUA_GOLDEN_TWOHANDER},
            {IT_CRYSTAL_TWOHANDER, IT_GORN_CRYSTAL_TWOHANDER, IT_KWAI_CRYSTAL_TWOHANDER, IT_PURPLE_CRYSTAL_TWOHANDER,
             IT_SKUA_CRYSTAL_TWOHANDER},
            {IT_TITANIUM_TWOHANDER, IT_GORN_TITANIUM_TWOHANDER, IT_KWAI_TITANIUM_TWOHANDER,
             IT_PURPLE_TITANIUM_TWOHANDER, IT_SKUA_TITANIUM_TWOHANDER},
    };
    OpenWorld w;
    game().item_pool.init();
    srandom(11);
    /* a unique item exists once: the world's own are removed first */
    for (const auto &row : rows) {
        for (int in = 1; in < MAXITEM; in++) {
            for (int s = 1; s < 5; s++) {
                if (world.items[in].used != USE_EMPTY && world.items[in].temp == row[s]) {
                    world.items[in].used = USE_EMPTY;
                }
            }
        }
    }
    int evil = chars_where(is_npc, 1).at(0);
    world.chars[evil].alignment = -1000;
    capture_stderr([&] {
        for (const auto &row : rows) {
            std::set<int> seen;
            for (int k = 0; k < 6000; k++) {
                int in = Item::create_for(row[0], Character(evil)).nr();
                REQUIRE(in);
                seen.insert(world.items[in].temp);
                world.items[in].used = USE_EMPTY;
            }
            CHECK(seen == std::set<int>(row, row + 5));
        }
    });
}

TEST_CASE("rules: dropping items and characters: on a tile, near it, near it as seen from another, moving")
{
    OpenWorld w;
    Digest d;
    Rng r(0xd809);

    ensure_see_map();
    game().item_pool.init();
    srandom(79);
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() == 400);
    /* make the ground harder: walls, deathtraps, taverns, sprites, blocking items, arrivals */
    for (int k = 0; k < 40000; k++) {
        int m = r.range(MAPX * 2, MAPX * (MAPY - 2) - 1);
        struct map &t = world.map[m];
        if (t.ch || t.it) {
            continue;
        }
        switch (r.next(12)) {
        case 0:
            t.flags |= MF_MOVEBLOCK;
            break;
        case 1:
            t.flags |= MF_DEATHTRAP;
            break;
        case 2:
            t.flags |= MF_TAVERN;
            break;
        case 3:
            t.fsprite = 1;
            break;
        case 4:
            t.to_ch = npcs[r.next(400)];
            break;
        default:
            break;
        }
    }
    capture_stderr([&] {
        /* the edges: x 1 and a drop past the right edge (the next row's first tile) */
        for (int k = 0; k < 40; k++) {
            int y = r.range(3, MAPY - 4);
            for (int m : {1 + y * MAPX, (y + 1) * MAPX}) {
                world.map[m].flags &= ~(MF_MOVEBLOCK | MF_DEATHTRAP | MF_TAVERN);
                world.map[m].ch = world.map[m].to_ch = world.map[m].it = 0;
                world.map[m].fsprite = 0;
            }
            int in = STATS_ITEM1 + 1100 + k;
            craft_item(in, r, 1, 0);
            d.add(Item(in).drop_at(MAPX, y));
            d.add(Item(in).drop_at(-1, y + 1));
            int cn = npcs[k];
            game().map.remove(Character(cn));
            d.add(Character(cn).place_at(1, y));
            d.add(world.chars[cn].x);
            game().map.remove(Character(cn));
            d.add(Character(cn).transfer_to(-1, y));
            d.add(world.chars[cn].x);
            d.add(world.chars[cn].y);
        }
        /* crowds: many items and characters around the same spots, until there is no room */
        for (int spot = 0; spot < 30; spot++) {
            int c = npcs[spot * 7];
            int x = world.chars[c].x, y = world.chars[c].y;
            for (int k = 0; k < 28; k++) {
                int in = STATS_ITEM1 + 1150 + spot * 28 + k; /* up to STATS_ITEM1 + 1989 */
                craft_item(in, r, 1, 0);
                d.add(Item(in).drop_near(x + 1, y));
                d.add(world.items[in].x);
                d.add(world.items[in].y);
            }
            for (int k = 0; k < 40; k++) {
                int cn = npcs[(spot * 13 + k) % 400];
                if (cn == c || world.chars[cn].used != USE_ACTIVE) {
                    continue;
                }
                int ok;
                if (k % 3 == 0) {
                    ok = Character(cn).transfer_to(x, y);
                } else {
                    game().map.remove(Character(cn));
                    int ox = world.chars[cn].x, oy = world.chars[cn].y;
                    ok = k % 3 == 1 ? Character(cn).place_near(x - 1, y) : Character(cn).place_near(x, y + 1, x, y);
                    if (!ok) {
                        world.chars[cn].x = world.chars[cn].tox = ox;
                        world.chars[cn].y = world.chars[cn].toy = oy;
                        game().map.place(Character(cn));
                    }
                }
                d.add(ok);
                d.add(world.chars[cn].x);
                d.add(world.chars[cn].y);
            }
            fold_area(d, x, y, 5);
        }
        for (int round = 0; round < 8000; round++) {
            int x = r.next(20) == 0 ? r.range(-2, MAPX + 1) : r.range(1, MAPX - 2);
            int y = r.next(20) == 0 ? r.range(-2, MAPY + 1) : r.range(1, MAPY - 2);
            if (r.next(3) == 0) { /* near some NPC: crowded */
                int c = npcs[r.next(400)];
                x = world.chars[c].x + r.range(-2, 2);
                y = world.chars[c].y + r.range(-2, 2);
            }
            int k = r.next(6);
            if (k < 2) {
                int in = STATS_ITEM1 + round % 1000;
                craft_item(in, r, 1, r.next(3) == 0 ? IF_MOVEBLOCK : 0);
                world.items[in].active = r.next(2) ? r.range(1, 100) : 0;
                world.items[in].light[0] = r.next(2) ? r.range(1, 60) : 0;
                world.items[in].light[1] = r.next(2) ? r.range(1, 60) : 0;
                world.items[in].carried = r.range(1, 1000);
                int ok = k == 0 ? Item(in).drop_at(x, y) : Item(in).drop_near(x, y);
                d.add(ok);
                fold_item(d, in);
                if (ok) {
                    fold_area(d, world.items[in].x, world.items[in].y, 2);
                }
            } else {
                int cn = npcs[r.next(400)];
                if (world.chars[cn].used != USE_ACTIVE) {
                    continue;
                }
                int ok;
                if (k == 5) {
                    ok = Character(r.next(30) == 0 ? (r.next(2) ? 0 : MAXCHARS) : cn).transfer_to(x, y);
                } else {
                    game().map.remove(Character(cn));
                    int ox = world.chars[cn].x, oy = world.chars[cn].y;
                    if (k == 2) {
                        ok = Character(cn).place_at(x, y);
                    } else if (k == 3) {
                        ok = Character(cn).place_near(x, y);
                    } else {
                        int xs = x + r.range(-3, 3), ys = y + r.range(-3, 3);
                        ok = Character(cn).place_near(x, y, r.next(3) ? x : xs, r.next(3) ? y : ys);
                    }
                    if (!ok) { /* back where it was */
                        world.chars[cn].x = world.chars[cn].tox = ox;
                        world.chars[cn].y = world.chars[cn].toy = oy;
                        game().map.place(Character(cn));
                    }
                }
                d.add(ok);
                d.add(world.chars[cn].x);
                d.add(world.chars[cn].y);
                d.add(world.chars[cn].tox);
                d.add(world.chars[cn].toy);
                d.add(world.chars[cn].status);
                d.add(world.chars[cn].attack_cn);
                d.add(world.chars[cn].goto_x);
                fold_area(d, world.chars[cn].x, world.chars[cn].y, 1);
            }
        }
    });
    CHECK(d.h == 14719511199857425701ULL);
}

TEST_CASE("rules: giving items to characters, taking them back, taking worn items off, destroying all they have")
{
    OpenWorld w;
    Digest d;
    Rng r(0x9e7a);

    game().item_pool.init();
    std::vector<int> npcs = chars_where(is_npc, 200);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 1);
    int empty = 0;
    for (int cn = 1; cn < MAXCHARS && !empty; cn++) {
        if (world.chars[cn].used == USE_EMPTY) {
            empty = cn;
        }
    }
    capture_stderr([&] {
        for (int round = 0; round < 6000; round++) {
            int cn = r.next(10) == 0   ? pl[0]
                     : r.next(30) == 0 ? (r.next(3) == 0 ? 0
                                          : r.next(2)    ? empty
                                                         : MAXCHARS)
                                       : npcs[r.next(200)];
            int in = STATS_ITEM1 + round % 1500;
            craft_item(in, r, 1, 0);
            world.items[in].x = r.range(1, 100);
            world.items[in].y = r.range(1, 100);
            world.items[in].carried = r.range(1, 1000);
            int k = r.next(5);
            if (cn > 0 && cn < MAXCHARS && r.next(4) == 0) {
                int full = r.next(2) ? 40 : r.range(30, 39);
                for (int n = 0; n < full; n++) {
                    if (!world.chars[cn].item[n]) {
                        world.chars[cn].item[n] = STATS_ITEM1 + 1600 + n;
                    }
                }
            }
            if (k == 0) {
                int item = r.next(20) == 0 ? (r.next(2) ? 0 : MAXITEM + r.next(3)) : in;
                d.add(Character(cn).take(Item(item)));
            } else if (k == 1 && cn > 0 && cn < MAXCHARS) {
                struct character &c = world.chars[cn];
                int where = r.next(4);
                if (where == 0) {
                    c.citem = in;
                } else if (where == 1) {
                    c.item[r.next(40)] = in;
                } else if (where == 2) {
                    c.worn[r.next(20)] = in;
                }
                d.add(Character(cn).release(Item(in)));
            } else if (k == 2 && cn > 0 && cn < MAXCHARS) {
                int slot = r.next(20);
                if (r.next(2)) {
                    world.chars[cn].worn[slot] = in;
                }
                d.add(Character(cn).take_off(slot));
            } else if (k == 3 && cn > 0 && cn < MAXCHARS && r.next(10) == 0) {
                struct character &c = world.chars[cn];
                for (int n = 0; n < 62; n++) {
                    c.depot[n] = r.next(3) == 0 ? STATS_ITEM1 + 1700 + n : 0;
                    if (c.depot[n]) {
                        craft_item(STATS_ITEM1 + 1700 + n, r, 1, 0);
                    }
                }
                for (int n = 0; n < 20; n++) {
                    c.spell[n] = r.next(4) == 0 ? STATS_ITEM1 + 1800 + n : 0;
                    if (c.spell[n]) {
                        craft_item(STATS_ITEM1 + 1800 + n, r, 1, IF_SPELL);
                    }
                }
                c.citem = r.next(3) == 0 ? (0x80000000u | 500) : r.next(2) ? (unsigned)in : 0;
                Character(cn).destroy_items();
                for (int n = 0; n < 62; n++) {
                    d.add(world.items[STATS_ITEM1 + 1700 + n].used);
                }
                for (int n = 0; n < 20; n++) {
                    d.add(world.items[STATS_ITEM1 + 1800 + n].used);
                }
            } else {
                continue;
            }
            fold_item(d, in);
            if (cn > 0 && cn < MAXCHARS) {
                fold_char(d, cn);
                /* the made-up inventory goes again */
                for (int n = 0; n < 40; n++) {
                    if (world.chars[cn].item[n] >= (unsigned)STATS_ITEM1) {
                        world.chars[cn].item[n] = 0;
                    }
                }
                for (int n = 0; n < 20; n++) {
                    if (world.chars[cn].worn[n] >= (unsigned)STATS_ITEM1) {
                        world.chars[cn].worn[n] = 0;
                    }
                }
                if (world.chars[cn].citem >= (unsigned)STATS_ITEM1 && !(world.chars[cn].citem & 0x80000000)) {
                    world.chars[cn].citem = 0;
                }
            }
        }
    });
    CHECK(d.h == 12248430751368322654ULL);
}
