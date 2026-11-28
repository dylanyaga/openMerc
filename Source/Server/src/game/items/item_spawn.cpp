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
#include "core/funcs.h"
#include "core/raise_cost.h"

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
    int group, n, cnt, cc, base, pts = 0, m, z, tmp, sbase, miss = 0;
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

    cc = Character::create(tmp, 0).nr();
    if (!Character(cc).place_near(world.items[in].x, world.items[in].y)) {
        xlog("use_crystal (%d,%d): drop_char failed", world.items[in].x, world.items[in].y);
        world.chars[cc].used = USE_EMPTY;
        return 0;
    }

    world.chars[cc].data[CHD_GROUP] = group;

    do {
        m = RANDOM(64) + 128 + (RANDOM(64) + 64) * MAPX;
    } while (!Tile(m).can_enter());

    world.chars[cc].goto_x = m % MAPX;
    world.chars[cc].goto_y = m / MAPX;
    world.chars[cc].data[NPD_RANDWALK] = 18 * 20;
    world.chars[cc].data[NPD_MAKELIGHT] = 1;

    strcpy(world.chars[cc].text[0], "Yes! Die, %s!");
    strcpy(world.chars[cc].text[1], "Yahoo! An enemy! Prepare to die, %s!");
    strcpy(world.chars[cc].text[3], "Thank you %s! Everything is better than being here.");
    world.chars[cc].data[NPD_DEATHTALK] = 33;

    base = sbase * 5 + RANDOM(5);
    world.chars[cc].data[0] = base;

    for (n = 0; n < 5; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, world.chars[cc].attrib[n][3]);
        world.chars[cc].attrib[n][0] = max(10, min(world.chars[cc].attrib[n][2], tmp));
    }

    for (n = 0; n < 50; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, world.chars[cc].skill[n][3]);
        if (world.chars[cc].skill[n][2]) {
            world.chars[cc].skill[n][0] = min(world.chars[cc].skill[n][2], tmp);
        }
    }

    world.chars[cc].hp[0] = crystal_points(world.chars[cc].hp[2], base);
    world.chars[cc].end[0] = crystal_points(world.chars[cc].end[2], base);
    world.chars[cc].mana[0] = crystal_points(world.chars[cc].mana[2], base);

    // calculate experience
    for (z = 0; z < 5; z++) {
        for (m = 10; m < world.chars[cc].attrib[z][0]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < world.chars[cc].hp[0]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < world.chars[cc].end[0]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < world.chars[cc].mana[0]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < 50; z++) {
        for (m = 1; m < world.chars[cc].skill[z][0]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    world.chars[cc].points_tot = pts;
    world.chars[cc].gold = base * base + 1;
    world.chars[cc].a_hp = 999999;
    world.chars[cc].a_end = 999999;
    if (world.chars[cc].skill[SK_MEDIT][0] > 0) {
        world.chars[cc].a_mana = 1000000;
    } else {
        world.chars[cc].a_mana = RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * 100;
    }

    world.chars[cc].alignment = -RANDOM(7500);

    xlog("Created %s (%d) with base %d in Random Dungeon", world.chars[cc].name, cc, base);

    if (world.chars[cc].attrib[AT_AGIL][0] >= 90 && world.chars[cc].attrib[AT_STREN][0] >= 90) // titanium
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(94, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(95, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(98, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(97, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(99, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(96, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 72 && world.chars[cc].attrib[AT_STREN][0] >= 72) //crystal
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(75, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(76, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(79, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(78, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(80, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(77, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 40 && world.chars[cc].attrib[AT_STREN][0] >= 40) //gold
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(69, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(71, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(73, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(72, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(74, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(70, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 24 && world.chars[cc].attrib[AT_STREN][0] >= 24) //steel
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(63, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(65, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(67, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(66, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(68, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(64, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 16 && world.chars[cc].attrib[AT_STREN][0] >= 16) //bronze
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(57, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(59, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(61, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(60, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(62, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(58, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 12 && world.chars[cc].attrib[AT_STREN][0] >= 12) //leather
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(51, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(53, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(55, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(54, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(56, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(52, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 10 && world.chars[cc].attrib[AT_STREN][0] >= 10) //cloth
    {
        tmp = world.chars[cc].worn[WN_HEAD] = Item::create_for(39, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_BODY] = Item::create_for(42, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_ARMS] = Item::create_for(44, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_LEGS] = Item::create_for(43, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_FEET] = Item::create_for(41, Character(cc)).nr();
        world.items[tmp].carried = cc;
        tmp = world.chars[cc].worn[WN_CLOAK] = Item::create_for(40, Character(cc)).nr();
        world.items[tmp].carried = cc;
    }

    if (world.chars[cc].skill[SK_TWOHAND][0] >= 60 && world.chars[cc].attrib[AT_AGIL][0] >= 50 &&
        world.chars[cc].attrib[AT_STREN][0] >= 75) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(125, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_TWOHAND][0] >= 45 && world.chars[cc].attrib[AT_AGIL][0] >= 40 &&
               world.chars[cc].attrib[AT_STREN][0] >= 60) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(38, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_TWOHAND][0] >= 30 && world.chars[cc].attrib[AT_AGIL][0] >= 30 &&
               world.chars[cc].attrib[AT_STREN][0] >= 40) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(37, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_TWOHAND][0] >= 15 && world.chars[cc].attrib[AT_AGIL][0] >= 20 &&
               world.chars[cc].attrib[AT_STREN][0] >= 24) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(36, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_TWOHAND][0] >= 1 && world.chars[cc].attrib[AT_AGIL][0] >= 10 &&
               world.chars[cc].attrib[AT_STREN][0] >= 12) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(35, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_SWORD][0] >= 60 && world.chars[cc].attrib[AT_AGIL][0] >= 32 &&
               world.chars[cc].attrib[AT_STREN][0] >= 56) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(524, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_SWORD][0] >= 45 && world.chars[cc].attrib[AT_AGIL][0] >= 24 &&
               world.chars[cc].attrib[AT_STREN][0] >= 48) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(34, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_SWORD][0] >= 30 && world.chars[cc].attrib[AT_AGIL][0] >= 16 &&
               world.chars[cc].attrib[AT_STREN][0] >= 32) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(33, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_SWORD][0] >= 15 && world.chars[cc].attrib[AT_AGIL][0] >= 12 &&
               world.chars[cc].attrib[AT_STREN][0] >= 16) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(32, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_SWORD][0] >= 1 && world.chars[cc].attrib[AT_AGIL][0] >= 8 &&
               world.chars[cc].attrib[AT_STREN][0] >= 8) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(31, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_DAGGER][0] >= 60 && world.chars[cc].attrib[AT_AGIL][0] >= 30 &&
               world.chars[cc].attrib[AT_STREN][0] >= 18) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(523, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_DAGGER][0] >= 45 && world.chars[cc].attrib[AT_AGIL][0] >= 24 &&
               world.chars[cc].attrib[AT_STREN][0] >= 14) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(30, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_DAGGER][0] >= 30 && world.chars[cc].attrib[AT_AGIL][0] >= 16 &&
               world.chars[cc].attrib[AT_STREN][0] >= 10) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(29, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_DAGGER][0] >= 15 && world.chars[cc].attrib[AT_AGIL][0] >= 12 &&
               world.chars[cc].attrib[AT_STREN][0] >= 8) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(28, Character(cc)).nr();
        world.items[tmp].carried = cc;
    } else if (world.chars[cc].skill[SK_DAGGER][0] >= 1 && world.chars[cc].attrib[AT_AGIL][0] >= 1 &&
               world.chars[cc].attrib[AT_STREN][0] >= 1) {
        tmp = world.chars[cc].worn[WN_RHAND] = Item::create_for(27, Character(cc)).nr();
        world.items[tmp].carried = cc;
    }

    if (RANDOM(30) == 0 && base > 5) {
        Character(cc).take(Item(tmp = Item::create(RANDOM(2) + 273).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    if (RANDOM(60) == 0 && base > 15) {
        Character(cc).take(Item(tmp = Item::create(RANDOM(2) + 192).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    if (RANDOM(150) == 0 && base > 20) {
        Character(cc).take(Item(tmp = Item::create(RANDOM(9) + 181).nr()));
        xlog("  got %s", world.items[tmp].name);
    }

    Character(cc).update();

    return miss;
}

int CrystalKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int cnt = 0;

    while (use_crystal_sub(cn, in) > 4 && cnt < 4) {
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
    int in = it.nr();
    int group, n, cnt, cc, m, tmp, in2, maxcnt;

    group = world.items[in].data[IDD_SKULL_GROUP];
    tmp = world.items[in].data[IDD_SKULL_TEMPLATE];
    maxcnt = world.items[in].data[IDD_SKULL_MAX];

    for (n = 3; n < 10; n++) {
        if ((m = world.items[in].data[n]) == 0) {
            break;
        }
        if ((in2 = world.map[m].it) == 0) {
            return 0;
        }
        if (world.items[in2].driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_ACTIVE && !(world.chars[n].flags & CF_BODY) &&
            world.chars[n].data[CHD_GROUP] == group) {
            cnt++;
        }
    }

    if (cnt > maxcnt) {
        return 0;
    }

    cc = Npc::spawn(tmp, 0).nr();
    if (!Character(cc).place_near(world.items[in].x, world.items[in].y)) {
        xlog("mine_respawn (%d,%d): drop_char failed", world.items[in].x, world.items[in].y);
        world.chars[cc].used = USE_EMPTY;
        return 0;
    }

    Character(cc).update();

    return 1;
}

int SpawnKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, temp;

    if (world.items[in].active) {
        return 0;
    }

    if (cn && world.items[in].data[IDD_SPAWN_NEEDS]) {
        if (!(in2 = world.chars[cn].citem) || (in2 & 0x80000000)) {
            return 0;
        }
        if (world.items[in2].temp != world.items[in].data[IDD_SPAWN_NEEDS]) {
            return 0;
        }
        world.items[in2].used = USE_EMPTY;
        world.chars[cn].citem = 0;
    }

    if ((temp = world.items[in].data[IDD_SPAWN_TEMPLATE]) != 0) {
        fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, world.char_templates[temp].x, world.char_templates[temp].y, temp);
    }

    return 1;
}

int GraveKind::use(Character c, Item it) const
{
    int in = it.nr();
    int cc;

    // get previously spawned character
    cc = world.items[in].data[IDD_GRAVE_SPAWNED];
    // still alive? then don't spawn new one
    if (world.chars[cc].data[0] == in && !(world.chars[cc].flags & CF_BODY) && world.chars[cc].used) {
        return 1;
    }

    cc = Npc::spawn(CT_UNDEAD, 0).nr();
    if (!Character(cc).place_near(world.items[in].x, world.items[in].y)) {
        Character(cc).destroy_items();
        world.chars[cc].used = USE_EMPTY;
        return 1;
    }

    // create link between item and character
    world.chars[cc].data[0] = in;
    world.items[in].data[IDD_GRAVE_SPAWNED] = cc;

    return 1;
}

int GargoyleKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int cc;

    if (!cn) {
        return 0;
    }
    if (!world.items[in].carried) {
        return 0;
    }

    cc = Character::create(325, 1).nr();
    if (!Character(cc).place_near(world.chars[cn].x, world.chars[cn].y)) {
        world.chars[cc].used = USE_EMPTY;
        Character(cn).log(0, "The Gargoyle could not materialize.\n");
        return 0;
    }

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    world.chars[cc].data[CHD_GROUP] = 65536 + cn;     // set group
    world.chars[cc].data[NPD_HELPGROUP] = 65536 + cn; // protect all other members of this group

    world.chars[cc].data[CHD_MASTER] = cn;                                       // obey and protect char
    world.chars[cc].data[NPD_FOLLOW] = cn;                                       // follow char
    world.chars[cc].data[NPD_DIEAT] = world.globals->ticker + (TICKS * 60 * 15); // self destruction

    return 1;
}

int GrolmKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int cc;

    if (!cn) {
        return 0;
    }
    if (!world.items[in].carried) {
        return 0;
    }

    cc = Character::create(577, 1).nr();
    if (!Character(cc).place_near(world.chars[cn].x, world.chars[cn].y)) {
        world.chars[cc].used = USE_EMPTY;
        Character(cn).log(0, "The Grolm could not materialize.\n");
        return 0;
    }

    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    world.chars[cc].data[CHD_GROUP] = 65536 + cn;     // set group
    world.chars[cc].data[NPD_HELPGROUP] = 65536 + cn; // protect all other members of this group

    world.chars[cc].data[CHD_MASTER] = cn;                                       // obey and protect char
    world.chars[cc].data[NPD_FOLLOW] = cn;                                       // follow char
    world.chars[cc].data[NPD_DIEAT] = world.globals->ticker + (TICKS * 60 * 15); // self destruction

    return 1;
}

int PrisonerKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int co;

    if (world.items[in].active) {
        return 0;
    }
    if (!cn) {
        return 0;
    }

    co = Npc::spawn(world.items[in].data[IDD_PRISONER_TEMPLATE], 0).nr();
    if (!co) {
        return 0;
    }

    if (!Character(co).place_near(world.items[in].x, world.items[in].y)) {
        Character(co).destroy_items();
        world.chars[co].used = USE_EMPTY;
        return 0;
    }

    world.chars[co].data[0] = cn;

    return 1;
}
