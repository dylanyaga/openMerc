/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that act when stepped on: traps, portals, teleport tiles, fire floors. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"
#include "app/game.h"

static void trap1(int cn, int in)
{
    int n;

    if ((n = world.items[in].data[IDD_TRAP_LINK])) {
        in = world.map[n].it;
        if (!in || world.items[in].active || world.items[in].data[0]) {
            Character(cn).log(0, "You stepped on a trap, but nothing happened!\n");
            return;
        }
    }

    n = RANDOM(12);
    in = world.chars[cn].worn[n];

    if (in) {
        Character(cn).log(0, "You triggered an acid attack. Your %s desintegrated.\n", world.items[in].name);
        chlog(cn, "Stepped on Acid Trap, %s (t=%d) vanished", world.items[in].name, world.items[in].temp);
        world.items[in].used = USE_EMPTY;
        world.chars[cn].worn[n] = 0;
        Character(cn).update();
    } else {
        Character(cn).log(0, "You triggered an acid attack, but it hit only your skin.\n");
        chlog(cn, "Stepped on Acid Trap");
        Character(cn).hurt(Character(), 350, 0);
    }
}

static void trap2(int cn, int tmp)
{
    int cc;

    cc = Npc::spawn(tmp, 0).nr();
    if (!Character(cc).place_near(world.chars[cn].x, world.chars[cn].y)) {
        xlog("drop failed");
        world.chars[cc].used = USE_EMPTY;
        return;
    }
    Character(cc).update();
    world.chars[cc].attack_cn = cn;
}

/* traps:
   data[0] = type
 */

static void start_trap(int cn, int in)
{
    if (world.items[in].duration) {
        world.items[in].active = world.items[in].duration;
        if (world.items[in].light[0] != world.items[in].light[1] && world.items[in].x > 0) {
            game().map.add_light(world.items[in].x, world.items[in].y,
                                 world.items[in].light[1] - world.items[in].light[0]);
        }
    }

    switch (world.items[in].data[IDD_TRAP_TYPE]) {
    case 0:
        chlog(cn, "Stepped on Arrow Trap");
        Character(cn).log(0, "You feel a sudden pain!\n");
        Character(cn).hurt(Character(), 250, 0);
        break;

    case 1:
        chlog(cn, "Stepped on Attack Trigger Trap");
        Character(cn).log(0, "You hear a loud croaking noise!\n");
        game().map.area_notify(Character(cn), Character(), world.items[in].x, world.items[in].y, NT_HITME, cn, 0, 0, 0);
        break;

    case 2:
        trap1(cn, in);
        break;
    case 3:
        trap2(cn, 323);
        break;
    case 4:
        trap2(cn, 324);
        break;
    default:
        Character(cn).log(0, "Phew. Must be your lucky day today.\n");
        break;
    }
}

int TrapKind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    if (world.chars[cn].flags & (CF_PLAYER)) {
        start_trap(cn, in);
    } else {
        Character(cn).log(0, "You stepped on a trap. Fortunately, nothing happened.\n");
    }

    return 0;
}

void TrapKind::step_off(Character c, Item it) const
{
    int in = it.nr();

    if (world.items[in].active) {
        world.items[in].active = 0;
        if (world.items[in].light[0] != world.items[in].light[1] && world.items[in].x > 0) {
            game().map.add_light(world.items[in].x, world.items[in].y,
                                 world.items[in].light[0] - world.items[in].light[1]);
        }
    }
}

int Lab13Gate1Kind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int flag = 0;
    int n;

    if (!(world.chars[cn].kindred & KIN_HARAKIM) && !(world.chars[cn].kindred & KIN_TEMPLAR) &&
        !(world.chars[cn].kindred & KIN_MERCENARY) && !(world.chars[cn].kindred & KIN_SORCERER) &&
        !(world.chars[cn].kindred & KIN_WARRIOR)) {
        Character(cn).log(0, "This portal opens only for Harakim, Templars, Mercenaries, Warrior and Sorcerers.\n");
        return -1;
    }

    if (world.chars[cn].citem) {
        flag = 1;
    }

    for (n = 0; n < 40 && !flag; n++) {
        if (world.chars[cn].item[n]) {
            flag = 1;
        }
    }

    for (n = 0; n < 20 && !flag; n++) {
        if (world.chars[cn].worn[n]) {
            flag = 1;
        }
    }

    if (flag) {
        Character(cn).log(0, "You may not pass unless you leave all your items behind.\n");
        return -1;
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) != 0) {
            world.items[in].used = USE_EMPTY;
            world.chars[cn].spell[n] = 0;
        }
    }
    Character(cn).update();

    return 1;
}

int Lab13Gate2Kind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int x, y, co, n, flag = 0, in2;

    if (!IS_PLAYER(cn)) {
        return -1;
    }

    for (x = 48; x <= 80 && !flag; x++) {
        for (y = 594; y <= 608 && !flag; y++) {
            if ((co = world.map[x + y * MAPX].ch) != 0 && co != cn && (world.chars[co].flags & (CF_PLAYER))) {
                flag = 1;
            }
            if ((in2 = world.map[x + y * MAPX].it) != 0 &&
                (world.items[in2].temp == IT_GORGE13KEY || world.items[in2].temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    for (x = 38; x <= 48 && !flag; x++) {
        for (y = 593; y <= 602 && !flag; y++) {
            if ((co = world.map[x + y * MAPX].ch) != 0 && co != cn && (world.chars[co].flags & (CF_PLAYER))) {
                flag = 1;
            }
            if ((in2 = world.map[x + y * MAPX].it) != 0 &&
                (world.items[in2].temp == IT_GORGE13KEY || world.items[in2].temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    if (flag == 2) {
        Character(cn).log(0, "The Final Test is waiting for a certain item to expire, please try again later.\n");
        return -1;
    }

    if (flag) {
        Character(cn).log(0, "You may not pass while another player is inside.\n");
        return -1;
    }

    for (n = flag = 0; n < MAXCHARS; n++) {
        if (world.chars[n].used != USE_ACTIVE || (world.chars[n].flags & CF_BODY)) {
            continue;
        }
        if (world.chars[n].temp != CT_GATEKEEPER) {
            continue;
        }
        if (world.chars[n].a_hp > world.chars[n].hp[5] * 900 && world.chars[n].a_mana > world.chars[n].mana[5] * 900) {
            flag = 1;
        }
        break;
    }
    if (!flag) {
        Character(cn).log(0, "The Gatekeeper is currently busy. Please try again in a few minutes.\n");
        return -1;
    }

    if (!world.items[IN_LAB13DOOR].data[IDD_DOOR_LOCKED]) {
        Character(cn).log(0, "The doors aren't closed again yet. Please try again in a few minutes.\n");
        return -1;
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) != 0) {
            world.items[in].used = USE_EMPTY;
            world.chars[cn].spell[n] = 0;
        }
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) != 0 && world.items[in2].temp == IT_GORGE13KEY) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
        }
    }
    if ((in2 = world.chars[cn].citem) != 0 && !(in2 & 0x80000000) && world.items[in2].temp == IT_GORGE13KEY) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
    }
    Character(cn).update();

    return 1;
}

int ArenaGateKind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int nr, co, in2, n, flag = 0;
    int xs, ys, xe, ye, x, y;

    if ((in2 = world.chars[cn].citem) && !(in2 & 0x80000000) && world.items[in2].temp == IT_ARENANOTE) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        flag = 1;
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) != 0 && world.items[in2].temp == IT_ARENANOTE) {
            flag = 1;
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
        }
    }

    if (flag) {
        Character(cn).log(1, "A winner! You gain one arena-rank!\n");
        world.chars[cn].data[CHD_ARENAMONSTER]++;
        world.chars[cn].data[23] = 1; // (sic) arena "fight running" flag in the CHD_KILLS_BELOW slot
        return 1;
    }

    nr = world.chars[cn].data[CHD_ARENAMONSTER];
    nr += CT_PENTA1ST;
    if (nr > CT_ARENALAST) {
        Character(cn).log(1, "Please tell the gods to add more potent monsters to the arena.\n");
        return -1;
    }

    xs = world.items[in].data[IDD_ARENA_FROM] % MAPX;
    ys = world.items[in].data[IDD_ARENA_FROM] / MAPX;
    xe = world.items[in].data[IDD_ARENA_TO] % MAPX;
    ye = world.items[in].data[IDD_ARENA_TO] / MAPX;

    if (world.chars[cn].frx >= xs && world.chars[cn].frx <= xe && world.chars[cn].fry >= ys &&
        world.chars[cn].fry <= ye) {
        Character(cn).log(1, "You forfeit this fight.\n");
        return 1;
    }

    for (x = xs; x <= xe; x++) {
        for (y = ys; y <= ye; y++) {
            if (world.map[x + y * MAPX].ch) {
                Character(cn).log(1, "The arena is busy. Please come back later.\n");
                return -1;
            }
        }
    }

    co = Npc::spawn(nr, 0).nr();
    if (!Character(co).place_near(world.items[in].data[IDD_ARENA_SPAWN] % MAPX,
                                  world.items[in].data[IDD_ARENA_SPAWN] / MAPX)) {
        Character(cn).log(1, "Please tell the gods that the arena isn't working.\n");
        return -1;
    }

    world.chars[co].data[NPD_DIEAT] = world.globals->ticker + TICKS * 60 * 5;

    in = Item::create(IT_ARENANOTE).nr();
    Character(co).take(Item(in));

    world.chars[cn].data[23] = 0; // (sic) see above: shares the CHD_KILLS_BELOW slot

    return 1;
}

/* CS, 991127: Teleport tile */
int FloorPortalKind::use(Character c, Item it) const
{
    return ItemKind::use(c, it);
}

int FloorPortalKind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int m, x, y, j, m2, m3;
    static int loc_off[] = {0, -MAPX, MAPX, 1, -1};

    if (cn <= 0) {
        xlog("step_teleport(): cn = %d", cn);
        return -1;
    }
    x = world.items[in].data[IDD_TELE_X];
    y = world.items[in].data[IDD_TELE_Y];
    if (!SANEXY(x, y)) {
        xlog("step_teleport(): bad coordinates in item %d", in);
        return -1;
    }
    m = XY2M(x, y);
    m3 = 0;
    /* check for unoccupied landing spot */
    for (j = 0; j < (int)ARRAYSIZE(loc_off); j++) {
        m2 = m + loc_off[j];
        if (world.map[m2].flags & MF_MOVEBLOCK) {
            continue;
        }
        if (world.map[m2].ch) {
            continue;
        }
        if (world.map[m2].to_ch) {
            continue;
        }
        if ((in = world.map[m2].it) != 0 && (world.items[in].flags & IF_MOVEBLOCK)) {
            continue;
        }
        if (world.map[m2].flags & (MF_TAVERN | MF_DEATHTRAP)) {
            continue;
        }
        m3 = m2;
        break;
    }
    if (m3 == 0) {
        // target occupied: fail silently
        return -1;
    }
    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    game().map.remove(Character(cn));

    /* mostly copied from game().map.place(Character()) */
    world.chars[cn].status = 0;
    world.chars[cn].attack_cn = 0;
    world.chars[cn].skill_nr = 0;
    world.chars[cn].goto_x = 0;

    // instead of game().map.place(Character(cn));
    world.map[m3].ch = cn;
    world.map[m3].to_ch = 0;
    world.chars[cn].x = m3 % MAPX;
    world.chars[cn].y = m3 / MAPX;
    game().map.area_notify(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, NT_SEE, cn, 0, 0, 0);

    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    return 2; // TELEPORT_SUCCESS
}

int CampfireKind::step(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2;

    Character(cn).log(0, "Outch!\n");

    in2 = Item::create(IT_BLANK).nr();

    strcpy(world.items[in2].name, "Fire");
    strcpy(world.items[in2].reference, "fire");
    strcpy(world.items[in2].description, "Fire.");

    world.items[in2].hp[0] = -5000;
    world.items[in2].active = world.items[in2].duration = 1;
    world.items[in2].flags = IF_SPELL | IF_PERMSPELL;
    world.items[in2].temp = world.items[in].temp;
    world.items[in2].sprite[1] = world.items[in].sprite[1];

    add_spell(cn, in2);

    return 0;
}

void CampfireKind::step_off(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n, in2;

    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n]) && world.items[in2].temp == world.items[in].temp) {
            break;
        }
    }
    if (n == 20) {
        return;
    }

    world.items[in2].used = USE_EMPTY;
    world.chars[cn].spell[n] = 0;
}

int step_driver(int cn, int in)
{
    return item_kind(world.items[in].driver).step(Character(cn), Item(in));
}

void step_driver_remove(int cn, int in)
{
    item_kind(world.items[in].driver).step_off(Character(cn), Item(in));
}
