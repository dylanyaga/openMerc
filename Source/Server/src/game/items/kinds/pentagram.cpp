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
#include <algorithm>
#include <functional>
#include <stdio.h>
#include <vector>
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

/* each of its three places without a guard gets one */
static void call_guards(Item pentagram)
{
    for (int n = 1; n < 4; n++) {
        if (guard_missing(pentagram, n)) {
            pentagram.set_data(n, spawn_penta_enemy(pentagram).nr());
        }
    }
}

/* the highest rank that may switch on a pentagram of this level */
static int highest_rank(int level)
{
    return level + (level < 5 ? 5 : level < 7 ? 6 : level < 9 ? 7 : level < 11 ? 8 : 9);
}

/* the experience a pentagram of this number is worth */
static int worth_of(int number)
{
    return number * number / 7 + 1;
}

/* tells c which of his count, the five with the highest numbers, and sets what they will give him together */
static void count_best(Character c, std::vector<int> numbers)
{
    int exp = 0;

    std::ranges::sort(numbers, std::greater());
    if (!numbers.empty()) {
        c.log(1, "You're holding:\n");
    }
    for (size_t n = 0; n < numbers.size() && n < 5; n++) {
        const int worth = worth_of(numbers[n]);

        c.log(1, "Pentagram %3d, worth %5d point%s.\n", numbers[n], worth, worth == 1 ? "" : "s");
        exp += worth;
    }
    c->player.pent_exp = exp;
    c.log(1,
          "Your pentagrammas are worth a total of %d experience points. Note that only the highest 5 "
          "pentagrammas count towards your experience bonus.\n",
          exp);
}

int PentagramKind::use(Character c, Item it) const
{
    if (it->active) {
        if (c) {
            c.log(0, "This pentagram is already active.\n");
        } else {
            call_guards(it);
        }
        return 0;
    }

    const int highest = highest_rank((int)PentagramData(it).level());
    if (c.rank() > highest) {
        c.log(0, "You cannot use this pentagram. It is reserved for rank %s and below.\n",
              rank_name[min(23, max(0, highest))]);
        return 0;
    }

    const int number = (int)PentagramData(it).number();
    PentagramData(it).set_activator(c.nr());
    it->duration = -1;

    c.log(1, "You activated the pentagram with the value %d. It is worth %d experience point%s.\n", number,
          worth_of(number), number == 1 ? "" : "s");

    int all = 0, active = 0;
    std::vector<int> own; /* the numbers of those c switched on */

    for (Item pent : Item::all()) {
        if (pent->driver != IDR_PENTAGRAM) {
            continue;
        }
        all++;
        if (pent != it && pent->active != (unsigned int)-1) {
            continue;
        }
        active++;
        if (PentagramData(pent).activator() == (unsigned int)c.nr() && PentagramData(pent).number()) {
            own.push_back((int)PentagramData(pent).number());
        }
    }

    count_best(c, own);
    c.log(1, "There are %d pentagrammas total, of which %d are active.\n", all, active);

    chlog(c.nr(), "Activated pentagram %d (%d of %d)", number, active, game().pentagrams.needed());

    if (active >= game().pentagrams.needed()) {
        solved_pentagram(c, it);
        return 0;
    }
    call_guards(it);
    return 1;
}

/* each step of the blood coming back is a picture of its sprite */
static void show_blood(Item it)
{
    it->sprite[0] = (unsigned short)game().sprites.in_row(it->sprite[0], (int)BloodPentagramData(it).state());
}

static int blood_penta_use(Character c, Item it)
{
    c.log(1, "You try to wipe off the blood, but it seems to be coming back slowly.\n");
    BloodPentagramData(it).set_state(1);
    show_blood(it);

    return 1;
}

static void blood_penta_expire(Item it)
{
    if (BloodPentagramData(it).state()) {
        BloodPentagramData(it).set_state(BloodPentagramData(it).state() + 1);
        if (BloodPentagramData(it).state() > 7) {
            BloodPentagramData(it).set_state(0);
        }
        show_blood(it);
    }
}

namespace {

const PentagramKind pentagram_object{};
/* Black Stronghold blood pentagram (item_pentagram.cpp) */
const UserKind blood_penta{{.use_by = blood_penta_use, .expire = blood_penta_expire}};
} // namespace

const ItemKind &pentagram_kind = pentagram_object;
const ItemKind &blood_penta_kind = blood_penta;
