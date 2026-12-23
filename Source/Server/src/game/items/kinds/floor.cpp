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
 * Item kinds (game/items/kinds/item_kind.h): what is stepped on (FloorKind): traps,
 * portals and gates in the floor.
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

static int arena_gate_step(Character c, Item it)
{
    int nr, in2, flag = 0;
    int xs, ys, xe, ye, x, y;

    if ((in2 = c.hand().item().nr()) && Item(in2)->temp == IT_ARENANOTE) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
        flag = 1;
    }

    for (auto [slot, item] : c.inventory()) {
        if (item->temp == IT_ARENANOTE) {
            flag = 1;
            c->item[slot] = 0;
            item->used = USE_EMPTY;
        }
    }

    if (flag) {
        c.log(1, "A winner! You gain one arena-rank!\n");
        c->player.arena_monster++;
        c->player.arena_fight = 1; // (sic) the slot is shared with the kills below the rank
        return 1;
    }

    nr = c->player.arena_monster;
    nr += CT_PENTA1ST;
    if (nr > CT_ARENALAST) {
        c.log(1, "Please tell the gods to add more potent monsters to the arena.\n");
        return -1;
    }

    xs = ArenaData(it).from() % MAPX;
    ys = ArenaData(it).from() / MAPX;
    xe = ArenaData(it).to() % MAPX;
    ye = ArenaData(it).to() / MAPX;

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
    if (!monster.place_near(ArenaData(it).spawn() % MAPX, ArenaData(it).spawn() / MAPX)) {
        c.log(1, "Please tell the gods that the arena isn't working.\n");
        return -1;
    }

    monster->npc.die_at = globals()->ticker + minutes(5);

    monster.take(Item::create(IT_ARENANOTE));

    c->player.arena_fight = 0; // (sic) see above

    return 1;
}

static int campfire_step(Character c, Item it)
{
    c.log(0, "Outch!\n");

    Item fire = Item::create(IT_BLANK);

    copy_text(fire->name, "Fire");
    copy_text(fire->reference, "fire");
    copy_text(fire->description, "Fire.");

    fire->hp[IB_WORN] = -5000;
    fire->active = fire->duration = 1;
    fire->flags = IF_SPELL | IF_PERMSPELL;
    fire->temp = it->temp;
    fire->sprite[1] = it->sprite[1];

    c.add_effect(fire);

    return 0;
}

static void campfire_step_off(Character c, Item it)
{
    int n, in2;

    for (n = 0; n < MAXSPELL; n++) {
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

/* CS, 991127: Teleport tile */
static int floor_portal_step(Character c, Item it)
{
    int m, x, y, j, m2, m3;
    static int loc_off[] = {0, -MAPX, MAPX, 1, -1};

    if (c.nr() <= 0) {
        xlog("step_teleport(): cn = %d", c.nr());
        return -1;
    }
    x = TeleportData(it).x();
    y = TeleportData(it).y();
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
    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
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
    game().map.notice_see(c);

    c.show_effect(FX_GOODMAGIC);
    c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
    return 2; // TELEPORT_SUCCESS
}

static int lab13_gate1_step(Character c, Item it)
{
    int flag = 0;
    int n;

    if (!(c->kindred & KIN_HARAKIM) && !(c->kindred & KIN_TEMPLAR) && !(c->kindred & KIN_MERCENARY) &&
        !(c->kindred & KIN_SORCERER) && !(c->kindred & KIN_WARRIOR)) {
        c.log(0, "This portal opens only for Harakim, Templars, Mercenaries, Warrior and Sorcerers.\n");
        return -1;
    }

    if (!c.hand().empty()) {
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

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }
    c.update();

    return 1;
}

static int lab13_gate2_step(Character c, Item it)
{
    int x, y, co, n, flag = 0, in2;

    if (!Character(c.nr()).is_player()) {
        return -1;
    }

    for (x = 48; x <= 80 && !flag; x++) {
        for (y = 594; y <= 608 && !flag; y++) {
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && Character(co).is_player()) {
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
            if ((co = Tile::at(x, y)->ch) != 0 && co != c.nr() && Character(co).is_player()) {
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
        if (Character(n)->used != USE_ACTIVE || Character(n).is_body()) {
            continue;
        }
        if (Character(n)->temp != CT_GATEKEEPER) {
            continue;
        }
        if (Character(n)->a_hp > Character(n)->hp[ST_TOTAL] * 900 &&
            Character(n)->a_mana > Character(n)->mana[ST_TOTAL] * 900) {
            flag = 1;
        }
        break;
    }
    if (!flag) {
        c.log(0, "The Gatekeeper is currently busy. Please try again in a few minutes.\n");
        return -1;
    }

    if (!DoorData(Item(IN_LAB13DOOR)).locked()) {
        c.log(0, "The doors aren't closed again yet. Please try again in a few minutes.\n");
        return -1;
    }

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            sp->used = USE_EMPTY;
            c->spell[n] = 0;
        }
    }

    for (auto [slot, item] : c.inventory()) {
        if (item->temp == IT_GORGE13KEY) {
            c->item[slot] = 0;
            item->used = USE_EMPTY;
        }
    }
    if ((in2 = c.hand().item().nr()) && Item(in2)->temp == IT_GORGE13KEY) {
        c.hand().clear();
        Item(in2)->used = USE_EMPTY;
    }
    c.update();

    return 1;
}

static void trap1(Character cn, int in)
{
    int n;

    if ((n = TrapData(Item(in)).link())) {
        in = Tile(n)->it;
        if (!in || Item(in)->active || Item(in)->data[0]) {
            cn.log(0, "You stepped on a trap, but nothing happened!\n");
            return;
        }
    }

    n = RANDOM(12);
    in = cn->worn[n];

    if (in) {
        cn.log(0, "You triggered an acid attack. Your %s desintegrated.\n", Item(in)->name);
        chlog(cn.nr(), "Stepped on Acid Trap, %s (t=%d) vanished", Item(in)->name, Item(in)->temp);
        Item(in)->used = USE_EMPTY;
        cn->worn[n] = 0;
        cn.update();
    } else {
        cn.log(0, "You triggered an acid attack, but it hit only your skin.\n");
        chlog(cn.nr(), "Stepped on Acid Trap");
        cn.hurt(Character(), 350, 0);
    }
}

static void trap2(Character cn, int tmp)
{
    int cc;

    cc = Npc::spawn(tmp, 0).nr();
    if (!Character(cc).place_near(cn->x, cn->y)) {
        xlog("drop failed");
        Character(cc)->used = USE_EMPTY;
        return;
    }
    Character(cc).update();
    Character(cc)->attack_cn = cn.nr();
}

static void start_trap(Character cn, int in)
{
    if (Item(in)->duration) {
        Item(in)->active = Item(in)->duration;
        if (Item(in)->light[0] != Item(in)->light[1] && Item(in)->x > 0) {
            game().map.add_light(Item(in)->x, Item(in)->y, Item(in)->light[1] - Item(in)->light[0]);
        }
    }

    switch (TrapData(Item(in)).type()) {
    case 0:
        chlog(cn.nr(), "Stepped on Arrow Trap");
        cn.log(0, "You feel a sudden pain!\n");
        cn.hurt(Character(), 250, 0);
        break;

    case 1:
        chlog(cn.nr(), "Stepped on Attack Trigger Trap");
        cn.log(0, "You hear a loud croaking noise!\n");
        game().map.notice_hit_me(cn, Item(in)->x, Item(in)->y);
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
        cn.log(0, "Phew. Must be your lucky day today.\n");
        break;
    }
}

static int trap_step(Character c, Item it)
{
    if (c.is_player()) {
        start_trap(c, it.nr());
    } else {
        c.log(0, "You stepped on a trap. Fortunately, nothing happened.\n");
    }

    return 0;
}

static void trap_step_off(Character c, Item it)
{
    if (it->active) {
        it->active = 0;
        if (it->light[0] != it->light[1] && it->x > 0) {
            game().map.add_light(it->x, it->y, it->light[0] - it->light[1]);
        }
    }
}

namespace {

/* arena portal (item_step.cpp) */
const FloorKind arena_gate{{.step = arena_gate_step}};
/* campfire: a fire floor (item_step.cpp) */
const FloorKind campfire{{.step = campfire_step, .step_off = campfire_step_off}};
/* floor trap portals (item_step.cpp); only stepped on: using one does
   nothing (it is highlighted as a hint) */
const FloorKind floor_portal{{.step = floor_portal_step}};
/* magic gate 1 in lab 13 (item_step.cpp) */
const FloorKind lab13_gate1{{.step = lab13_gate1_step}};
/* magic gate 2 in lab 13, clan pentagram (item_step.cpp) */
const FloorKind lab13_gate2{{.step = lab13_gate2_step}};
/* traps (item_step.cpp) */
const FloorKind trap{{.step = trap_step, .step_off = trap_step_off}};
} // namespace

const ItemKind &arena_gate_kind = arena_gate;
const ItemKind &campfire_kind = campfire;
const ItemKind &floor_portal_kind = floor_portal;
const ItemKind &lab13_gate1_kind = lab13_gate1;
const ItemKind &lab13_gate2_kind = lab13_gate2;
const ItemKind &trap_kind = trap;
