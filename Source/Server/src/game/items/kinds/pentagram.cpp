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
 * Item kinds (game/items/kinds/item_kind.h): the pentagram quest's and the Black
 * Stronghold's pentagrams.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/items/item_pentagram.h"

namespace {

/* pentagram (pentagram quest) (item_pentagram.cpp) */
class PentagramKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

int PentagramKind::use(Character c, Item it) const
{
    int n, v, tot = 0, act = 0, b[5] = {0, 0, 0, 0, 0}, bv[5] = {0, 0, 0, 0, 0}, exp = 0, co, m;
    int r1, r2;

    if (it->active) {
        if (c.nr()) {
            c.log(0, "This pentagram is already active.\n");
        } else {
            for (m = 1; m < 4; m++) {
                if ((co = it.data(m)) == 0 || Character(co)->npc_state.spawned_by != it.nr() ||
                    Character(co)->used == USE_EMPTY || Character(co).is_body()) {
                    it.set_data(m, spawn_penta_enemy(it.nr()));
                }
            }
        }
        return 0;
    }

    r1 = c.rank();
    r2 = PentagramData(it).level();
    if (r2 < 5) {
        r2 += 5;
    } else if (r2 < 7) {
        r2 += 6;
    } else if (r2 < 9) {
        r2 += 7;
    } else if (r2 < 11) {
        r2 += 8;
    } else {
        r2 += 9;
    }

    if (r1 > r2) {
        c.log(0, "You cannot use this pentagram. It is reserved for rank %s and below.\n",
              rank_name[min(23, max(0, r2))]);
        return 0;
    }

    v = PentagramData(it).number();
    PentagramData(it).set_activator(c.nr());
    it->duration = -1;

    c.log(1, "You activated the pentagram with the value %d. It is worth %d experience point%s.\n", v, (v * v) / 7 + 1,
          v == 1 ? "" : "s");

    for (Item pent : Item::all()) {
        if (pent->driver != IDR_PENTAGRAM) {
            continue;
        }
        tot++;
        if (pent.nr() != it.nr() && pent->active != (unsigned int)-1) {
            continue;
        }
        act++;
        if (PentagramData(pent).activator() != (unsigned int)c.nr()) {
            continue;
        }

        v = PentagramData(pent).number();
        if (v > bv[0]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = bv[0];
            bv[0] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = b[0];
            b[0] = pent.nr();
        } else if (v > bv[1]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = pent.nr();
        } else if (v > bv[2]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = pent.nr();
        } else if (v > bv[3]) {
            bv[4] = bv[3];
            bv[3] = v;
            b[4] = b[3];
            b[3] = pent.nr();
        } else if (v > bv[4]) {
            bv[4] = v;
            b[4] = pent.nr();
        }
    }

    if (b[0]) {
        c.log(1, "You're holding:\n");
    }

    for (n = 0; n < 5; n++) {
        if (b[n]) {
            c.log(1, "Pentagram %3d, worth %5d point%s.\n", bv[n], (bv[n] * bv[n]) / 7 + 1, bv[n] == 1 ? "" : "s");
            exp += (bv[n] * bv[n]) / 7 + 1;
        }
    }
    c->player.pent_exp = exp;
    c.log(1,
          "Your pentagrammas are worth a total of %d experience points. Note that only the highest 5 "
          "pentagrammas count towards your experience bonus.\n",
          exp);
    c.log(1, "There are %d pentagrammas total, of which %d are active.\n", tot, act);

    chlog(c.nr(), "Activated pentagram %d (%d of %d)", PentagramData(it).number(), act, game().pentagrams.needed());

    if (act >= game().pentagrams.needed()) {
        solved_pentagram(c, it.nr());
        return 0;
    }

    for (m = 1; m < 4; m++) {
        if ((co = it.data(m)) == 0 || Character(co)->npc_state.spawned_by != it.nr() ||
            Character(co)->used == USE_EMPTY || Character(co).is_body()) {
            it.set_data(m, spawn_penta_enemy(it.nr()));
        }
    }

    return 1;
}

static int blood_penta_use(Character c, Item it)
{
    c.log(1, "You try to wipe off the blood, but it seems to be coming back slowly.\n");
    BloodPentagramData(it).set_state(1);
    it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();

    return 1;
}

static void blood_penta_expire(Item it)
{
    if (BloodPentagramData(it).state()) {
        BloodPentagramData(it).set_state(BloodPentagramData(it).state() + 1);
        if (BloodPentagramData(it).state() > 7) {
            BloodPentagramData(it).set_state(0);
        }
        it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();
    }
}

namespace {

const PentagramKind pentagram_object{};
/* Black Stronghold blood pentagram (item_pentagram.cpp) */
const UserKind blood_penta{{.use_by = blood_penta_use, .expire = blood_penta_expire}};
} // namespace

const ItemKind &pentagram_kind = pentagram_object;
const ItemKind &blood_penta_kind = blood_penta;
