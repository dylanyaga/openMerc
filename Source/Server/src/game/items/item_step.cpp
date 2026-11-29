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
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"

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
    if (c->flags & (CF_PLAYER)) {
        start_trap(c.nr(), it.nr());
    } else {
        c.log(0, "You stepped on a trap. Fortunately, nothing happened.\n");
    }

    return 0;
}

void TrapKind::step_off(Character c, Item it) const
{
    if (it->active) {
        it->active = 0;
        if (it->light[0] != it->light[1] && it->x > 0) {
            game().map.add_light(it->x, it->y, it->light[0] - it->light[1]);
        }
    }
}

int Lab13Gate1Kind::step(Character c, Item it) const
{
    int flag = 0;
    int n;

    if (!(c->kindred & KIN_HARAKIM) && !(c->kindred & KIN_TEMPLAR) && !(c->kindred & KIN_MERCENARY) &&
        !(c->kindred & KIN_SORCERER) && !(c->kindred & KIN_WARRIOR)) {
        c.log(0, "This portal opens only for Harakim, Templars, Mercenaries, Warrior and Sorcerers.\n");
        return -1;
    }

    if (c->citem) {
        flag = 1;
    }

    for (n = 0; n < 40 && !flag; n++) {
        if (c->item[n]) {
            flag = 1;
        }
    }

    for (n = 0; n < 20 && !flag; n++) {
        if (c->worn[n]) {
            flag = 1;
        }
    }

    if (flag) {
        c.log(0, "You may not pass unless you leave all your items behind.\n");
        return -1;
    }

    for (n = 0; n < 20; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }
    c.update();

    return 1;
}

int Lab13Gate2Kind::step(Character c, Item it) const
{
    int x, y, co, n, flag = 0, in2;

    if (!Character(c.nr()).is_player()) {
        return -1;
    }

    for (x = 48; x <= 80 && !flag; x++) {
        for (y = 594; y <= 608 && !flag; y++) {
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && (Character(co)->flags & (CF_PLAYER))) {
                flag = 1;
            }
            if ((in2 = Tile::at(x, y)->it) != 0 &&
                (Item(in2)->temp == IT_GORGE13KEY || Item(in2)->temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    for (x = 38; x <= 48 && !flag; x++) {
        for (y = 593; y <= 602 && !flag; y++) {
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && (Character(co)->flags & (CF_PLAYER))) {
                flag = 1;
            }
            if ((in2 = Tile::at(x, y)->it) != 0 &&
                (Item(in2)->temp == IT_GORGE13KEY || Item(in2)->temp == IT_TOMBSTONE)) {
                flag = 2;
            }
        }
    }

    if (flag == 2) {
        c.log(0, "The Final Test is waiting for a certain item to expire, please try again later.\n");
        return -1;
    }

    if (flag) {
        c.log(0, "You may not pass while another player is inside.\n");
        return -1;
    }

    for (n = flag = 0; n < MAXCHARS; n++) {
        if (Character(n)->used != USE_ACTIVE || (Character(n)->flags & CF_BODY)) {
            continue;
        }
        if (Character(n)->temp != CT_GATEKEEPER) {
            continue;
        }
        if (Character(n)->a_hp > Character(n)->hp[5] * 900 && Character(n)->a_mana > Character(n)->mana[5] * 900) {
            flag = 1;
        }
        break;
    }
    if (!flag) {
        c.log(0, "The Gatekeeper is currently busy. Please try again in a few minutes.\n");
        return -1;
    }

    if (!Item(IN_LAB13DOOR).data(IDD_DOOR_LOCKED)) {
        c.log(0, "The doors aren't closed again yet. Please try again in a few minutes.\n");
        return -1;
    }

    for (n = 0; n < 20; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = c->item[n]) != 0 && Item(in2)->temp == IT_GORGE13KEY) {
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
        }
    }
    if ((in2 = c->citem) != 0 && !(in2 & 0x80000000) && Item(in2)->temp == IT_GORGE13KEY) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
    }
    c.update();

    return 1;
}

int ArenaGateKind::step(Character c, Item it) const
{
    int nr, in2, n, flag = 0;
    int xs, ys, xe, ye, x, y;

    if ((in2 = c->citem) && !(in2 & 0x80000000) && Item(in2)->temp == IT_ARENANOTE) {
        c->citem = 0;
        Item(in2)->used = USE_EMPTY;
        flag = 1;
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = c->item[n]) != 0 && Item(in2)->temp == IT_ARENANOTE) {
            flag = 1;
            c->item[n] = 0;
            Item(in2)->used = USE_EMPTY;
        }
    }

    if (flag) {
        c.log(1, "A winner! You gain one arena-rank!\n");
        c->data[CHD_ARENAMONSTER]++;
        c.set_data(23, 1); // (sic) arena "fight running" flag in the CHD_KILLS_BELOW slot
        return 1;
    }

    nr = c.data(CHD_ARENAMONSTER);
    nr += CT_PENTA1ST;
    if (nr > CT_ARENALAST) {
        c.log(1, "Please tell the gods to add more potent monsters to the arena.\n");
        return -1;
    }

    xs = it.data(IDD_ARENA_FROM) % MAPX;
    ys = it.data(IDD_ARENA_FROM) / MAPX;
    xe = it.data(IDD_ARENA_TO) % MAPX;
    ye = it.data(IDD_ARENA_TO) / MAPX;

    if (c->frx >= xs && c->frx <= xe && c->fry >= ys && c->fry <= ye) {
        c.log(1, "You forfeit this fight.\n");
        return 1;
    }

    for (x = xs; x <= xe; x++) {
        for (y = ys; y <= ye; y++) {
            if (Tile::at(x, y)->ch) {
                c.log(1, "The arena is busy. Please come back later.\n");
                return -1;
            }
        }
    }

    Character monster = Npc::spawn(nr, 0);
    if (!monster.place_near(it.data(IDD_ARENA_SPAWN) % MAPX, it.data(IDD_ARENA_SPAWN) / MAPX)) {
        c.log(1, "Please tell the gods that the arena isn't working.\n");
        return -1;
    }

    monster.set_data(NPD_DIEAT, world.globals->ticker + TICKS * 60 * 5);

    monster.take(Item::create(IT_ARENANOTE));

    c.set_data(23, 0); // (sic) see above: shares the CHD_KILLS_BELOW slot

    return 1;
}

/* CS, 991127: Teleport tile */
int FloorPortalKind::use(Character c, Item it) const
{
    return ItemKind::use(c, it);
}

int FloorPortalKind::step(Character c, Item it) const
{
    int m, x, y, j, m2, m3;
    static int loc_off[] = {0, -MAPX, MAPX, 1, -1};

    if (c.nr() <= 0) {
        xlog("step_teleport(): cn = %d", c.nr());
        return -1;
    }
    x = it.data(IDD_TELE_X);
    y = it.data(IDD_TELE_Y);
    if (!SANEXY(x, y)) {
        xlog("step_teleport(): bad coordinates in item %d", it.nr());
        return -1;
    }
    m = XY2M(x, y);
    m3 = 0;
    /* check for unoccupied landing spot */
    for (j = 0; j < (int)ARRAYSIZE(loc_off); j++) {
        m2 = m + loc_off[j];
        Tile t(m2);
        if (t->flags & MF_MOVEBLOCK) {
            continue;
        }
        if (t->ch) {
            continue;
        }
        if (t->to_ch) {
            continue;
        }
        if (t.item() && t.item().has(IF_MOVEBLOCK)) {
            continue;
        }
        if (t->flags & (MF_TAVERN | MF_DEATHTRAP)) {
            continue;
        }
        m3 = m2;
        break;
    }
    if (m3 == 0) {
        // target occupied: fail silently
        return -1;
    }
    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    game().map.remove(c);

    /* mostly copied from game().map.place(Character()) */
    c->status = 0;
    c->attack_cn = 0;
    c->skill_nr = 0;
    c->goto_x = 0;

    // instead of game().map.place(Character(cn));
    Tile(m3)->ch = c.nr();
    Tile(m3)->to_ch = 0;
    c->x = m3 % MAPX;
    c->y = m3 / MAPX;
    game().map.area_notify(c, Character(), c->x, c->y, NT_SEE, c.nr(), 0, 0, 0);

    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    return 2; // TELEPORT_SUCCESS
}

int CampfireKind::step(Character c, Item it) const
{
    c.log(0, "Outch!\n");

    Item fire = Item::create(IT_BLANK);

    strcpy(fire->name, "Fire");
    strcpy(fire->reference, "fire");
    strcpy(fire->description, "Fire.");

    fire->hp[0] = -5000;
    fire->active = fire->duration = 1;
    fire->flags = IF_SPELL | IF_PERMSPELL;
    fire->temp = it->temp;
    fire->sprite[1] = it->sprite[1];

    add_spell(c.nr(), fire.nr());

    return 0;
}

void CampfireKind::step_off(Character c, Item it) const
{
    int n, in2;

    for (n = 0; n < 20; n++) {
        if ((in2 = c->spell[n]) && Item(in2)->temp == it->temp) {
            break;
        }
    }
    if (n == 20) {
        return;
    }

    Item(in2)->used = USE_EMPTY;
    c->spell[n] = 0;
}

int Item::step_on(Character c) const
{
    return item_kind(driver()).step(c, *this);
}

void Item::step_off(Character c) const
{
    item_kind(driver()).step_off(c, *this);
}
