/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that bring NPCs into the world: crystals, skulls, spawn points, graves, prisoners, gargoyle and grolm figures. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effect_kind.h"

/* max(50, min(cap, base * 5 + RANDOM(50))) exactly as the old min/max
   macros computed it. They evaluated their arguments once to compare and
   again for the result, so RANDOM(50) is rolled up to four times and the
   value kept is not always the one compared. Legacy behaviour, kept on
   purpose: a fix (one roll) changes the spawned NPCs, as its own change. */
static int crystal_points(int cap, int base)
{
    auto capped = [&]() {
        return cap < base * 5 + RANDOM(50) ? cap : base * 5 + RANDOM(50);
    };

    return 50 > capped() ? 50 : capped();
}

static int use_crystal_sub(int cn, int in)
{
    int group, n, cnt, base, pts = 0, m, z, tmp, sbase, miss = 0;
    static int temps[6] = {CT_MERCENARY_M, CT_HARAKIM_M,     CT_MERCENARY_F,
                           CT_HARAKIM_F,   CT_SKELETON_RACE, CT_GHOST_RACE}; // (sic: not templars)
    int baseg[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

    group = world.items[in].data[IDD_CRYSTAL_GROUP];

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_ACTIVE && !(world.chars[n].flags & CF_BODY) &&
            world.chars[n].data[CHD_GROUP] == group) {
            base = world.chars[n].data[0];
            if (base > 99) {
                base = 99;
            }
            baseg[base / 5]++;
            cnt++;
        }
    }

    miss = world.items[in].data[IDD_CRYSTAL_COUNT] - cnt;
    if (miss <= 0) {
        return 0;
    }

    for (n = 0, sbase = 0, tmp = 999; n < 20; n++) {
        if (baseg[n] < tmp) {
            tmp = baseg[n];
            sbase = n;
        }
    }

    xlog("Randoms: smallest base is %d with %d (miss=%d)", sbase, tmp, miss);

    tmp = temps[RANDOM(6)];

    Character monster = Character::create(tmp, 0);
    if (!monster.place_near(world.items[in].x, world.items[in].y)) {
        xlog("use_crystal (%d,%d): drop_char failed", world.items[in].x, world.items[in].y);
        world.chars[monster.nr()].used = USE_EMPTY;
        return 0;
    }

    world.chars[monster.nr()].data[CHD_GROUP] = group;

    do {
        m = RANDOM(64) + 128 + (RANDOM(64) + 64) * MAPX;
    } while (!Tile(m).can_enter());

    world.chars[monster.nr()].goto_x = m % MAPX;
    world.chars[monster.nr()].goto_y = m / MAPX;
    world.chars[monster.nr()].data[NPD_RANDWALK] = 18 * 20;
    world.chars[monster.nr()].data[NPD_MAKELIGHT] = 1;

    strcpy(world.chars[monster.nr()].text[0], "Yes! Die, %s!");
    strcpy(world.chars[monster.nr()].text[1], "Yahoo! An enemy! Prepare to die, %s!");
    strcpy(world.chars[monster.nr()].text[3], "Thank you %s! Everything is better than being here.");
    world.chars[monster.nr()].data[NPD_DEATHTALK] = 33;

    base = sbase * 5 + RANDOM(5);
    world.chars[monster.nr()].data[0] = base;

    for (n = 0; n < 5; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, world.chars[monster.nr()].attrib[n][3]);
        world.chars[monster.nr()].attrib[n][0] = max(10, min(world.chars[monster.nr()].attrib[n][2], tmp));
    }

    for (n = 0; n < 50; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, world.chars[monster.nr()].skill[n][3]);
        if (world.chars[monster.nr()].skill[n][2]) {
            world.chars[monster.nr()].skill[n][0] = min(world.chars[monster.nr()].skill[n][2], tmp);
        }
    }

    world.chars[monster.nr()].hp[0] = crystal_points(world.chars[monster.nr()].hp[2], base);
    world.chars[monster.nr()].end[0] = crystal_points(world.chars[monster.nr()].end[2], base);
    world.chars[monster.nr()].mana[0] = crystal_points(world.chars[monster.nr()].mana[2], base);

    // calculate experience
    for (z = 0; z < 5; z++) {
        for (m = 10; m < world.chars[monster.nr()].attrib[z][0]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < world.chars[monster.nr()].hp[0]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < world.chars[monster.nr()].end[0]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < world.chars[monster.nr()].mana[0]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < 50; z++) {
        for (m = 1; m < world.chars[monster.nr()].skill[z][0]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    world.chars[monster.nr()].points_tot = pts;
    world.chars[monster.nr()].gold = base * base + 1;
    world.chars[monster.nr()].a_hp = 999999;
    world.chars[monster.nr()].a_end = 999999;
    if (world.chars[monster.nr()].skill[SK_MEDIT][0] > 0) {
        world.chars[monster.nr()].a_mana = 1000000;
    } else {
        world.chars[monster.nr()].a_mana = RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * 100;
    }

    world.chars[monster.nr()].alignment = -RANDOM(7500);

    xlog("Created %s (%d) with base %d in Random Dungeon", world.chars[monster.nr()].name, monster.nr(), base);

    if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 90 &&
        world.chars[monster.nr()].attrib[AT_STREN][0] >= 90) // titanium
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(94, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(95, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(98, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(97, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(99, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(96, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 72 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 72) //crystal
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(75, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(76, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(79, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(78, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(80, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(77, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 40 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 40) //gold
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(69, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(71, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(73, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(72, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(74, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(70, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 24 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 24) //steel
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(63, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(65, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(67, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(66, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(68, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(64, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 16 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 16) //bronze
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(57, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(59, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(61, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(60, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(62, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(58, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 12 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 12) //leather
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(51, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(53, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(55, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(54, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(56, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(52, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].attrib[AT_AGIL][0] >= 10 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 10) //cloth
    {
        tmp = world.chars[monster.nr()].worn[WN_HEAD] = Item::create_for(39, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_BODY] = Item::create_for(42, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_ARMS] = Item::create_for(44, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_LEGS] = Item::create_for(43, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_FEET] = Item::create_for(41, monster).nr();
        world.items[tmp].carried = monster.nr();
        tmp = world.chars[monster.nr()].worn[WN_CLOAK] = Item::create_for(40, monster).nr();
        world.items[tmp].carried = monster.nr();
    }

    if (world.chars[monster.nr()].skill[SK_TWOHAND][0] >= 60 && world.chars[monster.nr()].attrib[AT_AGIL][0] >= 50 &&
        world.chars[monster.nr()].attrib[AT_STREN][0] >= 75) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(125, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_TWOHAND][0] >= 45 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 40 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 60) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(38, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_TWOHAND][0] >= 30 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 30 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 40) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(37, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_TWOHAND][0] >= 15 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 20 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 24) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(36, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_TWOHAND][0] >= 1 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 10 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 12) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(35, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_SWORD][0] >= 60 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 32 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 56) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(524, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_SWORD][0] >= 45 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 24 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 48) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(34, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_SWORD][0] >= 30 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 16 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 32) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(33, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_SWORD][0] >= 15 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 12 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 16) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(32, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_SWORD][0] >= 1 && world.chars[monster.nr()].attrib[AT_AGIL][0] >= 8 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 8) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(31, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_DAGGER][0] >= 60 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 30 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 18) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(523, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_DAGGER][0] >= 45 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 24 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 14) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(30, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_DAGGER][0] >= 30 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 16 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 10) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(29, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_DAGGER][0] >= 15 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 12 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 8) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(28, monster).nr();
        world.items[tmp].carried = monster.nr();
    } else if (world.chars[monster.nr()].skill[SK_DAGGER][0] >= 1 &&
               world.chars[monster.nr()].attrib[AT_AGIL][0] >= 1 &&
               world.chars[monster.nr()].attrib[AT_STREN][0] >= 1) {
        tmp = world.chars[monster.nr()].worn[WN_RHAND] = Item::create_for(27, monster).nr();
        world.items[tmp].carried = monster.nr();
    }

    if (RANDOM(30) == 0 && base > 5) {
        monster.take(Item(tmp = Item::create(RANDOM(2) + 273).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    if (RANDOM(60) == 0 && base > 15) {
        monster.take(Item(tmp = Item::create(RANDOM(2) + 192).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    if (RANDOM(150) == 0 && base > 20) {
        monster.take(Item(tmp = Item::create(RANDOM(9) + 181).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    monster.update();

    return miss;
}

int CrystalKind::use(Character c, Item it) const
{
    int cnt = 0;

    while (use_crystal_sub(c.nr(), it.nr()) > 4 && cnt < 4) {
        cnt++;
    }

    if (!cnt) {
        return 1;
    } else {
        return 0;
    }
}

int SkullKind::use(Character c, Item it) const
{
    int group, n, cnt, m, tmp, in2, maxcnt;

    group = it.data(IDD_SKULL_GROUP);
    tmp = it.data(IDD_SKULL_TEMPLATE);
    maxcnt = it.data(IDD_SKULL_MAX);

    for (n = 3; n < 10; n++) {
        if ((m = it.data(n)) == 0) {
            break;
        }
        if ((in2 = Tile(m)->it) == 0) {
            return 0;
        }
        if (Item(in2)->driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_ACTIVE && !(Character(n)->flags & CF_BODY) &&
            Character(n).data(CHD_GROUP) == group) {
            cnt++;
        }
    }

    if (cnt > maxcnt) {
        return 0;
    }

    Character monster = Npc::spawn(tmp, 0);
    if (!monster.place_near(it->x, it->y)) {
        xlog("mine_respawn (%d,%d): drop_char failed", it->x, it->y);
        monster->used = USE_EMPTY;
        return 0;
    }

    monster.update();

    return 1;
}

int SpawnKind::use(Character c, Item it) const
{
    int in2, temp;

    if (it->active) {
        return 0;
    }

    if (c.nr() && it.data(IDD_SPAWN_NEEDS)) {
        if (!(in2 = c->citem) || (in2 & 0x80000000)) {
            return 0;
        }
        if (Item(in2)->temp != it.data(IDD_SPAWN_NEEDS)) {
            return 0;
        }
        Item(in2)->used = USE_EMPTY;
        c->citem = 0;
    }

    if ((temp = it.data(IDD_SPAWN_TEMPLATE)) != 0) {
        fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, CharTemplate(temp)->x, CharTemplate(temp)->y, temp);
    }

    return 1;
}

int GraveKind::use(Character c, Item it) const
{
    int cc;

    // get previously spawned character
    cc = it.data(IDD_GRAVE_SPAWNED);
    // still alive? then don't spawn new one
    if (Character(cc).data(0) == it.nr() && !(Character(cc)->flags & CF_BODY) && Character(cc)->used) {
        return 1;
    }

    cc = Npc::spawn(CT_UNDEAD, 0).nr();
    if (!Character(cc).place_near(it->x, it->y)) {
        Character(cc).destroy_items();
        Character(cc)->used = USE_EMPTY;
        return 1;
    }

    // create link between item and character
    Character(cc).set_data(0, it.nr());
    it.set_data(IDD_GRAVE_SPAWNED, cc);

    return 1;
}

int GargoyleKind::use(Character c, Item it) const
{
    if (!c) {
        return 0;
    }
    if (!it->carried) {
        return 0;
    }

    Character monster = Character::create(325, 1);
    if (!monster.place_near(c->x, c->y)) {
        monster->used = USE_EMPTY;
        c.log(0, "The Gargoyle could not materialize.\n");
        return 0;
    }

    c.release(it);
    it->used = USE_EMPTY;

    monster.set_data(CHD_GROUP, 65536 + c.nr());     // set group
    monster.set_data(NPD_HELPGROUP, 65536 + c.nr()); // protect all other members of this group

    monster.set_data(CHD_MASTER, c.nr());                                   // obey and protect char
    monster.set_data(NPD_FOLLOW, c.nr());                                   // follow char
    monster.set_data(NPD_DIEAT, world.globals->ticker + (TICKS * 60 * 15)); // self destruction

    return 1;
}

int GrolmKind::use(Character c, Item it) const
{
    if (!c) {
        return 0;
    }
    if (!it->carried) {
        return 0;
    }

    Character monster = Character::create(577, 1);
    if (!monster.place_near(c->x, c->y)) {
        monster->used = USE_EMPTY;
        c.log(0, "The Grolm could not materialize.\n");
        return 0;
    }

    c.release(it);
    it->used = USE_EMPTY;

    monster.set_data(CHD_GROUP, 65536 + c.nr());     // set group
    monster.set_data(NPD_HELPGROUP, 65536 + c.nr()); // protect all other members of this group

    monster.set_data(CHD_MASTER, c.nr());                                   // obey and protect char
    monster.set_data(NPD_FOLLOW, c.nr());                                   // follow char
    monster.set_data(NPD_DIEAT, world.globals->ticker + (TICKS * 60 * 15)); // self destruction

    return 1;
}

int PrisonerKind::use(Character c, Item it) const
{
    if (it->active) {
        return 0;
    }
    if (!c) {
        return 0;
    }

    Character prisoner = Npc::spawn(it.data(IDD_PRISONER_TEMPLATE), 0);
    if (!prisoner) {
        return 0;
    }

    if (!prisoner.place_near(it->x, it->y)) {
        prisoner.destroy_items();
        prisoner->used = USE_EMPTY;
        return 0;
    }

    prisoner.set_data(0, c.nr());

    return 1;
}
