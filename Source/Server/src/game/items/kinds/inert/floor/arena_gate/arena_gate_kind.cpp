/*
 * ArenaGateKind (game/items/kinds/inert/floor/arena_gate/arena_gate_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/arena_gate/arena_gate_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

int ArenaGateKind::step(Character c, Item it) const
{
    int nr, in2, flag = 0;
    int xs, ys, xe, ye, x, y;

    if ((in2 = c->citem) && !(in2 & 0x80000000) && Item(in2)->temp == IT_ARENANOTE) {
        c->citem = 0;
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

    monster.set_data(NPD_DIEAT, globals()->ticker + minutes(5));

    monster.take(Item::create(IT_ARENANOTE));

    c.set_data(23, 0); // (sic) see above: shares the CHD_KILLS_BELOW slot

    return 1;
}
